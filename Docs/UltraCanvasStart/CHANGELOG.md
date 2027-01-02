#### 2027-01-01 *0.4.11*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2027-01-01 *0.4.10*
- **On Ubuntu 24.04 it warns before it downloads an SDK that does not work
  there.** The Linux SDK links the library versions of Ubuntu 22.04. On 24.04
  the Tools step found nothing missing, the SDK was downloaded and unpacked,
  and only then the new project failed to link. The Framework step now says
  that the SDK is made for Ubuntu 22.04 and names the way that works, a clone
  built from source, and *Download* asks before it fetches the SDK. The same
  goes for every other Linux that is not built on Ubuntu 22.04; Linux Mint 21
  and Pop!_OS 22.04 are, and get no warning. `--update-check`, `--update-sdk`
  and the report of `--check` and `--plan` say it too.

#### 2026-12-31 *0.4.9*
- **A Mac is offered the newest SDK that has macOS files.** macOS is built
  after the other platforms, and only for the newest version, so the newest
  release often has no macOS archive for a while. *Newest SDK* on the
  Framework step then said "0.9.816 is out, without ... yet" and offered
  nothing, although 0.9.813 had one and was newer than the SDK in use. It now
  offers that version - *Download 0.9.813*, with the UltraCanvasStart of the
  same release linked - and says that 0.9.816 has none for this machine yet.
  `--update-check` and `--update-sdk` do the same, and so does every other
  platform a release lacks (Windows on ARM, macOS on Intel). The version is
  named in `pub/LATEST-<OS>-<arch>`, a new file beside `pub/LATEST`, asked for
  only when the newest version lacks this machine's archive; a server without
  it is answered as before.
- The scrollbars are the theme's, in the width chosen in UOS-Settings.

#### 2026-12-13 *0.4.8*
- **A dark look.** Under a dark desktop, or with the Theme button set to
  Dark, UltraCanvasStart kept the light page, white cards and light buttons
  of its design, with the theme's white text on them: most of the window
  could not be read. The window, the stepper, the cards and their rules, the
  texts and links, the buttons, fields and pickers, the Markdown views with
  their code chips, both consoles, the Tools step's rows and the Guide and
  Report dialogs now take the theme's colours under a dark look, and the
  whole window changes at once when the look does - the desktop's, or the
  one picked with the Theme button. The light look is unchanged
  (`UltraCanvasStartTheme.h` 0.4.0: each colour is a function, the design's
  constant under a light look and the theme's role under a dark one, kept on
  its element with `UltraCanvasThemeFollow`).

#### 2026-12-12 *0.4.7*
- **A theme of its own: System, Light or Dark.** A Theme button in the header, beside Guide and Report, opens the choice. System follows the desktop, Light and Dark hold for UltraCanvasStart alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-11-26 *0.4.6*
- **The output consoles' hint is readable.** On the Tools step ("The
  package manager's output appears here.") and the Build step, the empty
  console's hint and caret were drawn in the text area's colours for a light
  ground, dark grey on the dark console. They are light grey now
  (`UltraCanvasStartTheme.h` 0.3.4, `kConsoleHint`).
- **The Framework step offers the newest SDK, and moves a project to it.**
  Until now a build of UltraCanvasStart only knew the SDK of its own version.
  The first visit to step 4 now asks the server for `pub/LATEST`, the
  newest version, which the upload writes after every release (framework
  changelog: `sdk-website-latest`). A *Newest SDK* row compares it with the
  SDK in the prefix field (the version in its
  `UltraCanvasConfigVersion.cmake`, or the folder's name), or with this
  build's version when no prefix is set:
  - when it is newer and its `SHA256SUMS` lists this machine's archive,
    *Download <version>* fetches, checks and unpacks it like *Download*, and
    the UltraCanvasStart of that release is linked, because its Tools step
    knows what the newer SDK needs;
  - when that release has no archive for this machine, the row says so;
  - otherwise it says the SDK in use is the newest. *Check again* asks
    again.

  *Move a project...* points an existing project at the SDK in the prefix
  field. It sets `CMAKE_PREFIX_PATH` in the project's `CMakePresets.json` (or
  adds it), writes the file beside the old one and renames it over it, and
  removes `build/CMakeCache.txt`, where `find_package` kept the old SDK's
  folder. On the command line: `--update-check` (exit 3 when a newer SDK can
  be downloaded), `--update-sdk <folder>` and
  `--update-project <folder> --sdk <prefix>`. A new project's README says
  how. (`StartSdk` 0.4.0: `CheckSdkUpdate`, `ParseLatestVersion`,
  `SdkPrefixVersion`, `StartAppDownloadUrl`; `StartProject` 0.2.0:
  `RepointPresets`, `RepointProjectSdk`; tests
  `ParseLatestVersion_reads_the_first_line`,
  `RepointProjectSdk_rewrites_the_presets_and_drops_the_cache` and five
  more.)

#### 2026-11-13 *0.4.5*
- **On Linux with the SDK, Install also sets up the static plug-ins' link
  libraries.** The SDK's plug-ins are static archives that the skeleton
  links:
  - the CDR plug-in names librevenge, lcms2 and ICU;
  - the OCR plug-in names Tesseract, Leptonica and libarchive.

  These were in the optional CDR and OCR groups, and libarchive had no entry
  at all. On a clean Ubuntu 22.04 the skeleton stopped at `-lrevenge-0.0`,
  then at `-ltesseract`, `-llept` and `-larchive`. With the SDK chosen on
  Linux, the Tools step now checks and installs `librevenge-dev`,
  `liblcms2-dev`, `libicu-dev`, `libtesseract-dev`, `libleptonica-dev` and
  `libarchive-dev`, whatever groups are chosen. libarchive is a new entry in
  the OCR group. A build from source, and macOS and Windows, whose SDKs
  carry them in `deps/`, are unchanged (`StartPackages` 0.1.3,
  `DependenciesFor`; test `DependenciesFor_adds_the_sdk_plugins_link_libraries_on_linux`).
- **The Linux guide no longer says to set `LD_LIBRARY_PATH`.** The Linux SDK
  carries the run-time libraries its core needs, beside it, with an
  `$ORIGIN` runpath (framework changelog: `sdk-linux-clean-ubuntu`), so an
  application built against it starts from its build folder as it is.

#### 2026-11-03 *0.4.4*
- **Download fetches the SDK itself again, from start.ultraos.eu, checked
  against SHA256SUMS.** Step 4's *Download page* opened
  ultraos.eu/download-file in the browser, and you had to find the archive and
  pick it with *Unpack...*. Every release build of `main` now uploads its six
  SDK archives, with a `SHA256SUMS`, to
  `https://start.ultraos.eu/pub/<version>/` (framework changelog:
  `sdk-website-upload`). So *Download* asks for a folder, downloads this
  version's archive for this platform and architecture into it, and unpacks
  it there. It fills the SDK prefix in, as *Unpack...* does.
  - Steps:
    1. `SHA256SUMS` first: a 404 says the version is not on the server
       (yet), and names the GitHub release that has the same archive.
    2. The archive, into `<archive>.part`, with progress in the status line.
    3. Its SHA-256, which must be the one `SHA256SUMS` lists.
    4. Only then is it renamed to its own name.
  - A transfer that fails, an archive the sums do not list and a checksum
    that differs each end with a message saying which, and no file left
    behind.
  - The row under the matching SDK is *Download from*, the archive's own
    address, where *Download page* was.
  - A build without the network library opens that address in the browser
    instead.
  - The guide, the plan's SDK step and the step's explanation name the
    address and the button.
  - UltraNet is part of the core library now, so this adds nothing to what
    the application links. The download is `StartSdk` 0.3.0: `DownloadSdk`,
    `SdkDownloadBase`, `SdkDownloadUrl`, `SdkChecksumsUrl`, `ChecksumFor`
    and `SdkDownloadAvailable`; `SdkDownloadPage` is gone.
  - Tests: the addresses, `ChecksumFor` on `sha256sum` output, and
    `DownloadSdk` failing cleanly without a server.
  - Checked by hand against a local copy of the server's `/pub` layout, with
    the real 0.9.465 Linux SDK:
    - the archive arrived byte-identical and its SHA-256 matched;
    - a second download replaces it;
    - a wrong checksum, an unlisted archive, an unknown version and a listed
      but missing archive each fail with no file left.

#### 2026-10-17 *0.4.3*
- **The Tools step's switches can be flipped.** A missing or not checkable
  row's switch was a read-only indicator, so a click did nothing. It is a
  choice now: on (the default) installs that package with the rest, off
  leaves it out of *Install what is missing*, of the command shown above
  the rows and of the report (`(switched off, not installed)`). The badge
  says *N missing, M off*; with every missing one off, Install has nothing
  to do and says so. Installed rows stay on and locked, and the choice
  survives *Check again* (`Choices::skipped`, `Plan::SkippedCount`).
- **Windows without MSYS2: Install sets it up.** Before, the step said no
  package manager was found and Install stayed off - and the rows named no
  package, so their switches could not be flipped either, and Linux-only
  rows (X11, Xcursor, GTK 3) were listed. The checks now name MSYS2's
  packages (`InstallingPackageManager`), and Install runs, after one
  confirmation that lists every command: `winget install --id MSYS2.MSYS2`
  into `C:\msys64`, a first login shell that sets up pacman's keyring and
  runs `pacman -Syuu` (twice: a core update ends the first run, which may
  fail without stopping the install), then MSYS2's `pacman -S` for the
  missing ones. MSYS2 is detected again and the checks run. Without winget
  the output says to install App Installer or MSYS2 by hand. Every install
  command runs with the MSYS2 bin directories on its PATH and `MSYSTEM`
  set (`StartRunner` 0.1.1), so pacman's hooks find their programs.
- **An installed MSYS2 is updated before pacman installs.** On an old
  MSYS2 the package lists name files the mirrors no longer have, and
  `pacman -S` alone failed with 404s. Install now runs `pacman -Syuu` in a
  login shell twice (`Msys2UpdateSteps`; the first run may end in a core
  update without stopping the install), then `pacman -S`.
- **The install and build output appear as they come**, line by line,
  instead of when each command ends: the MSYS2 set-up and a large install
  take minutes. `RunStep` and `BuildProject` hand over the output through
  the framework's new `RunProcessCaptured` `onOutput` callback
  (framework changelog: `process-output-as-it-comes`).
  The window gathers it on the worker and shows it in one console update
  per 100 ms drain of its UI queue, not one per line, so a pacman or cmake
  run writing thousands of lines a second does not bury the UI.
- **Any stage of the stepper can be clicked**, ahead as well as back; Next
  and Back stay as one-step shortcuts. The stepper is locked while a
  check, an install or a build runs.

#### 2026-10-17 *0.4.2*
- **"None" among the AI assistants, first and in red.** Step 2 offers
  *None* - a local IDE or the compiler alone - before Claude Code, Codex,
  Copilot, Gemini and Other. It writes no instruction file and prepares no
  first prompt (the instruction-file and GitHub-only boxes turn off), and its
  guide says how to open the project in an IDE or build it from a terminal.
  `--assistant none` chooses it from the command line. The red comes from
  the segmented control's new per-segment text colour (framework changelog:
  `segmented-control-segment-text-color`).
- **The SDK comes from the UltraOS download page.** Step 4's *Download page*
  opens [ultraos.eu/download-file](https://ultraos.eu/download-file/) in the
  browser, where the archive the step names is downloaded; *Unpack...* picks
  the downloaded archive (through the file loader's dialog), unpacks it beside
  itself and fills the SDK prefix in - from the folder named like the archive
  first, then any SDK beside it, so the file need not keep its name. The
  GitHub release stays linked as *Also on GitHub*; the Actions-page row is
  gone. The application no longer downloads anything itself, so it no longer
  links UltraNet (`StartSdk` 0.2.0: `DownloadSdk`, `SdkDownloadAvailable` and
  `SdkReleaseAssetUrl` removed, `SdkUnpackedFolder` added).
- **"AI assistant", not "assistant"**, in step 2's heading, its card title,
  its hint and its status line.

#### 2026-10-15 *0.4.1*
- **No console window on Windows when it is started from the Start menu or
  Explorer.** `UltraCanvasStart.exe` is a GUI program now. Beside it,
  `UltraCanvasStart.com` is its console companion, which a prompt runs for
  the bare name: `UltraCanvasStart --check` starts the `.exe`, waits for it
  and returns its exit code, as before. Typed as `UltraCanvasStart.exe`, the
  prompt no longer waits (framework changelog:
  `windows-console-companions`).

#### 2026-10-12 *0.4.0*
- **Step 6, Build: the project compiled from the window.** The proof that
  the installation works: the two commands a programmer runs are shown for
  the project folder, *Build the project* runs them on the worker thread
  (`engine/StartBuild`: `cmake -S <folder> --preset default`, then
  `cmake --build <folder>/build --parallel N`, with the cmake the checks
  found and, on Windows, the MSYS2 bin directories on the child's PATH),
  cmake's output lands in a console, and a badge says *not built yet*,
  *building...*, *built* or *failed*. A failed build marks the step; so does
  leaving step 5 without a project. The first prompt and *Copy the report*
  move here, after the build, where the hand-over happens; step 5 keeps
  what was written. `--step 6` and `--page build` open it.
- **The engine tests compile the skeleton** against the SDK that
  `ULTRACANVAS_SDK_PREFIX` names, through `BuildProject`, and are skipped
  without the variable. CI sets it on every leg, so the guard runs there
  as well as on a developer's machine before a push.
- **The consoles are dark again.** The theme set a text area's
  `style.backgroundColor`, which the element never reads; the Install and
  Build output were light grey text on white. The background is set on
  the element now (`UltraCanvasStartTheme.h` 0.3.1), and the light
  consoles (the files preview, the first prompt) take the sidebar tint.

#### 2026-10-11 *0.3.2*
- **The project skeleton builds again.** Its `main.cpp` called
  `app.CreateWindow(config)`, a method the application class does not
  have, so `cmake --build` failed on the first line that mattered; it calls
  the framework's `CreateWindow(config)` now, as `Docs/GettingStarted.md`
  does. `test_project.cpp` pins the line.
- **`--create <folder>` writes the skeleton headless** (`--name <app>`,
  `--sdk <prefix>`, `--assistant <ai>`), and CI builds what it writes
  against the SDK of every leg with `cmake --preset default`, the way a
  programmer does, so the skeleton cannot stop compiling unnoticed again.

#### 2026-10-10 *0.3.1*
- **The Tools step shows each check with a switch, not a mark.** The list
  wrote a check mark or a cross before each tool and library, characters the
  bundled Ubuntu font does not have, and on Windows every line began with a
  box of hex digits. Each check is now a row: a switch that shows whether it
  is there (on and green: installed; off: missing, or not checkable without
  pkg-config), the name in bold, the version found or why it is missing and
  the package that provides it, the reason in orange. The switches show and
  do not set: a click changes nothing.
- **What *Install what is missing* will do is shown above the list.** A
  line under the buttons names the package manager, how many are missing
  and whether it asks for administrator rights, with the exact command
  under it - or says that no package manager was found, so Install cannot
  run here. The button is off in that case too, and the status line no
  longer says it runs the package manager.
- **The step header's check marks are drawn too**, by the framework's
  `UltraCanvasStepper` (`Docs/UltraCanvas/changelog.d/stepper-drawn-check.md`).
- The *Install output* console is smaller, giving the list the room, and
  every scrollbar in the application is half as wide and fully rounded.

#### 2026-10-10 *0.3.0*
- **A stepper instead of tabs** (`Docs/UltraCanvasStart/WorkflowProposal.md`,
  implemented). Five steps in the order the work happens, with Back and
  Next below the pane: **Your computer** (what was found, and the guide for
  any platform under it), **Features** (what the application needs, which
  assistant and how to install it), **Tools** (the checks run on entering;
  *Install what is missing*; going on with something missing is allowed and
  the step keeps the error marker until the checks pass), **Framework** (the
  prebuilt SDK, with *Download and unpack...* and *Find...*, or a clone built
  from source, with the clone command; the step carries the marker while
  the SDK is chosen and no prefix is set), **Project** (name, folder,
  *Create the project*; then the Done page with what was written, the three
  build commands, the first prompt for the assistant and *Copy the
  report*). The Guide and the Report are dialogs from the header, at any
  time, so neither is a step. The status band says which step it is and
  what Next does.
- **`--step <n>` opens the window on a step**; the old `--page` names map to
  their steps, and `--page guide` / `--page report` open the dialogs.

#### 2026-10-10 *0.2.0*
- **The assistant is a choice: Claude Code, Codex, Copilot, Gemini or
  another.** The repository is written for any of them (`AGENTS.md` is the
  vendor-neutral file, `llms-full.txt` the corpus), so the AI page offers
  the choice and shows that assistant's setup: whether its command-line
  tool was found (`claude`, `codex`, `copilot`, `gemini`), how to install
  and sign in, one action per line, how it picks up the repository's
  guidance (`CLAUDE.md`, `AGENTS.md`, `GEMINI.md`, or pasted instructions
  and the corpus for a chat), and the no-local-compiler workflow in its
  shape. The project gets the file that assistant reads, the first prompt
  names it, the plan and the report say which one, and `--assistant <ai>`
  chooses it on the command line. The System page lists every assistant
  found.
- **Segmented controls choose the platform and the assistant**, in the
  application's colours: the accent for the chosen segment, white for the
  others, a hairline border.
- **The window looks like UltraMail's.** A theme header (`ui/UltraCanvasStartTheme.h`,
  UltraMail's colours, type sizes and metrics) styles every page: a
  near-white page with white cards, one filled accent button per page and
  quiet secondary buttons, a header band with the name, version and what
  was detected, and a status band below the pages.
- **Links open, commands stand out, important things are bold.** The pages'
  prose is Markdown now (`engine/StartGuide`: the per-platform way in, the
  checks, the assistant page), shown in read-only Markdown views: every
  address is a link that opens in the browser, everything typed is `code` on
  a tinted chip, and what matters is bold. The System page's addresses are
  links too, and its paths can be selected and copied.
- **One action per instruction line.** The platform guides are numbered
  lists where each step is one thing to do; alternatives (the prebuilt SDK
  or a clone) are sub-bullets of their step. The guide names the SDK
  archive for the real version and architecture and links it to its
  release. The platform notes follow the same rule, and the report prints
  them plain. A test enforces it.
- **A structured System page.** Key/value rows in cards: *This computer*
  (platform, OS, architecture, distribution, the package manager with a
  found/not-found badge and its path, MSYS2 with a link to install it when
  missing, home, Claude Code with its version and path, git) and *The
  framework* (the version, the matching SDK archive, its download address,
  the release page, the workflow artifacts while a release is still
  building, and how this application fetches it), then the notes.
- **The Install page says where it stands.** A badge next to the buttons
  (*not checked yet*, *N missing*, *everything installed*); *Install what is
  missing* is enabled only while something is; the checks are a list with a
  mark, the version and the package to install; the package manager's
  output goes to a dark console.
- **The Markdown views' links are not underlined.** An underline runs
  through the hyphens and underscores of an archive name or an address; the
  accent colour and the hand cursor mark the links instead (the renderer
  honours `linkUnderline` now, framework changelog `markdown-link-underline`).
- **The application's docs reach the LLM corpus.** `Docs/UltraCanvasStart/`
  is indexed by `scripts/generate_llms_txt.py`, with the application's README
  mirrored into it as the module READMEs are.
- **`--page <name>` opens the window on a page** (platform, system, choices,
  install, project, ai, report) and `--for <os>` preselects that platform's
  guide in the window too, for screenshots and support.
- **A proposal for a stepper instead of tabs:**
  `Docs/UltraCanvasStart/WorkflowProposal.md` says what the tabs hide
  about the order of things and lays out the five-step flow that would
  replace Choices, Install and the SDK download on the Project page. Not
  implemented in this version.

#### 2026-10-09 *0.1.3*
- **The Linux SDK it downloads is a `.tar.xz`.** CI packs the Linux SDK
  with xz now, about 28% smaller than the gzip it was, so the Project page's
  *Download...* and the plan's SDK step name `UltraCanvas-SDK-Linux-<version>-<arch>.tar.xz`;
  macOS keeps `.tar.gz` and Windows `.zip`. The unpack step reads the archive
  by its contents, as before.

#### 2026-10-08 *0.1.2*
- **The Project page downloads the SDK.** Every release build of `main` now
  attaches the six SDK archives to the GitHub release `v<version>`, so
  *Download...* next to the SDK prefix fetches this version's archive for
  this platform and architecture from that fixed address into a folder you
  pick, unpacks it there and fills the prefix in. The plan's SDK step, the
  System page and the "not an SDK folder" message name that address; the
  Actions page stays the fallback while a release build is still running. A
  build without the network module puts the address on the clipboard
  instead.

#### 2026-10-05 *0.1.1*
- **The home folder and the MSYS2 installation are found under any user
  name.** `USERPROFILE`, `ProgramFiles`, `MSYS2_ROOT` and `WD` were read
  through the narrow `getenv`, which answers in the ANSI code page, so a
  home folder named in Thai or Cyrillic under code page 1252 was proposed
  with `?` in it and an MSYS2 under such a folder was not found. They are
  read with the framework's `GetEnvUtf8` now (framework changelog:
  `env-narrow`).

#### 2026-10-03 *0.1.0*
- **UltraCanvasStart: the setup application.** Sets a computer up for
  UltraCanvas development. It detects the platform, OS, architecture and
  package manager (apt, dnf, pacman, zypper, Homebrew, MSYS2), checks which
  tools and development libraries the chosen features need (programs by
  `--version`, libraries by `pkg-config`), installs the missing packages
  through the package manager (pkexec/sudo on Linux), names the matching
  prebuilt SDK artifact, writes a project skeleton (CMakeLists.txt, main.cpp,
  CMakePresets.json, README.md, CLAUDE.md) and explains how to work with
  Claude Code locally or through GitHub alone. The first page is the platform
  selector from `Docs/GettingStarted.md`, preselected to the detected OS, so
  another platform's instructions can be read too. Headless `--check`,
  `--plan`, `--for <os>`, `--all` modes for the terminal and CI.

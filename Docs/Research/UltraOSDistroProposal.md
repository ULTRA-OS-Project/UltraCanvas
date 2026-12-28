# ULTRA OS Linux Distribution (Proposal)

**Date:** 2026-12-12
**Status:** Phase 1 (the x86_64 PC edition) is being implemented in
[`Distro/`](../../Distro/README.md) since 2026-12-28; the later phases are a
plan.

How ULTRA OS becomes an installable Linux distribution: which distribution it
is based on, what the image contains, which hardware it targets and in which
order, and what this repository still has to provide.

Facts about this repository were read from the tree on the date above. Facts
about other projects (package names, versions, hardware support) are from
general knowledge and were **not verified** while writing; section 10 lists
them, with what has been checked since. Check each of the others before work
depends on it.

---

## 1. Decisions

| Question | Decision | Reason |
|---|---|---|
| Base distribution | **Debian stable with its backports** (now 13, trixie), for every target | The only candidate that covers x86_64 and all three ARM targets from one upstream; it is also what this code is built and tested on (section 2) |
| CachyOS (the first idea) | Not used | It has no ARM edition; pairing it with Arch Linux ARM means two upstreams whose versions drift apart |
| Relationship to the base | **Layer on it**: Debian's archive unchanged, plus one signed ULTRA OS repository on top | Forking the base means rebuilding thousands of packages for nothing a user sees |
| Package selection | **Built up from an empty list**, not stripped down from a desktop edition | Removing packages from a finished desktop leaves their configuration and dependencies behind |
| What runs under UltraDesktop | A Wayland compositor: **labwc**, from the first day (the X11 stage once planned for bring-up was not needed) | UltraDesktop is a shell, not a window manager (section 3) |
| labwc's version | Debian stable's own, 0.8.3 | It has the protocols UltraDesktop needs, and Debian keeps it secure; the backports carry no newer one |
| Target order | x86_64 PC, generic arm64 (virtual machine), Raspberry Pi, Snapdragon laptops, Apple Silicon | Set by the project owner |
| One base or two for Apple Silicon | One: Asahi's kernel and boot chain on Debian | Apple is the last target; a second base doubles packaging and testing for the targets before it. Re-check when phase 5 starts |

## 2. Why Debian

- **It is the tested platform.** CI builds Linux x86_64 and arm64 on Ubuntu
  22.04 (`.github/workflows/build.yml`), the Wayland build runs on Ubuntu
  24.04 (`wayland-build.yml`), and `Docs/GettingStarted.md` lists the
  dependencies as `apt` packages. There is no Arch build in the repository.
- **One upstream for both architectures**, with the same package versions, so
  one packaging recipe serves x86_64 and arm64.
- **The ARM board ecosystem is Debian-shaped**: Raspberry Pi OS and Armbian are
  Debian-based, so board support is borrowed rather than built.
- **A stable base forces far fewer rebuilds** than a rolling one, where every
  library bump upstream can break the UltraCanvas binaries.

What is given up: CachyOS's tuned kernel and its x86-64-v3 / v4 package
builds (a few percent on desktop workloads; an own tuned x86 kernel can follow
later), and freshness - Debian stable's kernel and Wayland stack are older, so
some packages (labwc, the kernel for Snapdragon) come from backports or the
ULTRA OS repository.

Alternatives considered:

| Base | ARM | Verdict |
|---|---|---|
| Fedora | First-class aarch64; the Asahi Remix covers Apple Silicon | Runner-up: the newest Wayland stack, but a release every six months, each supported about thirteen months |
| Ubuntu | Good arm64 | Canonical's trademark policy complicates redistributing its binaries in a derivative |
| openSUSE Tumbleweed | aarch64 supported | Viable; rolling, smaller ecosystem |
| CachyOS + Arch Linux ARM | A separate community port | Two unsynchronised upstreams |

## 3. What the repository has and what it lacks

**Has:**

- The desktop: `Apps/UltraDesktop` on `UltraCanvasDesktopShell`, with an X11
  backend the manual describes as complete and a Wayland backend
  (`-DULTRACANVAS_WAYLAND=ON`) on layer-shell, foreign-toplevel-management and
  ext-workspace.
- The applications in `Apps/` (`Docs/UltraOSApplicationOverview.md`), the
  settings application (UOS-Settings) and the store (UltraStore, per-user
  installs).
- Notifications (`org.freedesktop.Notifications` served by UltraMessage) and
  the notification area (UltraDesktop is the StatusNotifierWatcher). Both
  refuse to run beside another, so the image must not install a second one.
- A session lock surface (`WindowType::SessionLock`, `ext-session-lock-v1`).
- arm64 Linux builds in CI, and aarch64 prebuilts for the bundled wasmtime and
  tdlib.

**Lacks - each is work this plan needs:**

1. **A window manager or compositor.** `Docs/UltraDesktop/Manual.md`:
   UltraDesktop "needs a window manager, which keeps the window list and the
   virtual desktops". One has to be shipped and themed.
2. **A session.** No `wayland-sessions` / `xsessions` entry and no start
   script; `UltraDesktop.desktop` is `NoDisplay` because "the session starts
   the desktop".
3. **Distribution packaging.** `package-linux.sh` builds a portable bundle
   with its own libraries and leaves UltraDesktop and UltraSnip out on
   purpose. A distribution needs packages that install into `/usr` against the
   system's libraries. The CMake `install()` rules were confirmed for a few
   applications only (UltraViewer, UltraPaint, ArtCreator, UltraAIApp).
4. **A sign-in screen (greeter).** None in `Apps/`.
5. **A polkit authentication agent.** None found; without one, privileged
   actions (`pkexec`) cannot ask for a password.
6. **A terminal emulator.** None in `Apps/`.
7. **A system update front-end.** UltraStore installs applications per user;
   nothing drives `apt` for the system itself.
8. **A first-boot setup application** (user, language, Wi-Fi, disk resize).
   Needed from the Raspberry Pi phase on, where no installer runs.

Items 4 to 6 are filled with third-party programs at first and listed as
candidates for later UltraCanvas applications.

## 4. Structure

One desktop, many hardware layers:

| Package | Contents | Architectures |
|---|---|---|
| `ultracanvas` | The library, its media and locale files | x86_64, arm64 |
| `ultradesktop`, `ultraos-apps-*` | The desktop and the applications | x86_64, arm64 |
| `ultraos-session` | The session entry, the start script, the compositor's configuration and theme | all |
| `ultraos-branding` | Identity files, boot and sign-in themes, wallpapers, logos | all |
| `ultraos-desktop` | Meta-package: everything above plus the base services | all |
| `ultraos-hw-pc` | x86 PC kernel, firmware, boot loader | x86_64 |
| `ultraos-hw-rpi` | Raspberry Pi kernel, firmware, Mesa | arm64 |
| `ultraos-hw-qcom` | Snapdragon kernel, device trees, firmware handling | arm64 |
| `ultraos-hw-asahi` | Asahi kernel, boot chain, audio stack | arm64 |

`ultraos-desktop` is identical on every target; a new target adds one hardware
package and one image recipe. Keeping hardware out of the desktop package is
cheap now and expensive to retrofit.

Infrastructure: repositories for the packaging, the image recipes and the
branding; a signing key and an `ultraos-archive-keyring` package; builders for
x86_64 and arm64 that build in clean chroots; a signed apt repository
(`reprepro` or `aptly`) with a testing and a stable channel.

## 5. Base package list

Built up from Debian's minimal system:

- **Base:** kernel, firmware, boot loader, Plymouth, Mesa and the GPU drivers.
- **Services the desktop shell calls:** NetworkManager and BlueZ (the Wi-Fi and
  Bluetooth panels, `UltraCanvasWireless`), PipeWire with its PulseAudio
  service (the volume panel loads libpulse), systemd-logind and polkit (sign
  out, restart, shut down, lock), `xdg-desktop-portal` with a backend
  (screenshots on Wayland), CUPS, fonts.
- **The compositor:** labwc (or the X11 window manager during bring-up).
- **Not installed:** a notification daemon, a tray host (section 3).
- **Third-party for now:** a greeter (greetd or SDDM, themed), a polkit agent,
  a terminal emulator.
- **Open:** whether the first release also ships a mainstream browser beside
  UltraWeb, which is at 0.8 with its own engine.

## 6. Branding

Everything that carries the base distribution's name or picture:

- **Identity:** `/etc/os-release` and `/usr/lib/os-release` (`ID=ultraos`,
  `ID_LIKE=debian`), `lsb-release`, `/etc/issue`, the default host name.
  UltraCanvasStart chooses its package manager from these two fields
  (`PackageManagerForDistribution` looks for "debian" or "ubuntu").
- **Boot:** the boot loader's theme and menu entry names, the EFI boot label,
  the Plymouth theme.
- **Installer:** the image's name, label and publisher, its boot splash; the
  Calamares branding folder (logo, slideshow, colours, addresses) and package
  lists.
- **Desktop:** the greeter's theme, wallpapers, the `distributor-logo` icons,
  the compositor's title-bar theme, the logo system-information tools print.
- **Repository:** the apt source entries and the archive keyring.

Licence notices and upstream attribution stay. Debian's guidelines for
derivatives and its logo terms apply.

## 7. Phases

**Phase 1 - x86_64 PC edition.**

1. Debian packaging (`debian/`) for the library, the desktop and the
   applications, built for x86_64 and arm64 from the first day.
2. The session: entry, start script (compositor, D-Bus and systemd
   environment, portals, polkit agent, UltraDesktop), compositor theme.
3. The repository, the keyring and the builders.
4. Branding (section 6).
5. The installer ISO (`live-build` with Calamares).
6. Tests: QEMU under UEFI and BIOS; Intel, AMD and NVIDIA graphics; install,
   first boot, sign-in, Wi-Fi, sound, suspend, lock, update.

Where it stands (2026-12-28): 1 to 5 are done for x86_64, except the
repository's address and its signing key, which their owner has to provide. Of
6, this ran in a virtual machine: the start of the image with BIOS and with
UEFI and Secure Boot, up to the desktop and up to the installer; an
installation onto an empty disk with each of the two (the one with UEFI from an
earlier image, with a stand-in for the desktop); the first start from that
disk; and, on the system installed with BIOS, sign-in, lock and unlock.
**No real computer has run it yet**: graphics of Intel, AMD and NVIDIA, Wi-Fi,
sound and suspend are open. So are an update from the repository, an encrypted
disk, and an installation next to another system.

**Phase 2 - generic arm64 ISO.** The same recipe for arm64, booted in a
virtual machine. Nearly free once phase 1 exists; it gives CI an ARM target
and is the base of phase 4.

**Phase 3 - Raspberry Pi** (Pi 5 and Pi 4 with 4 GB or more).

- A flashable disk image (`rpi-image-gen` or `debos`), offered to Raspberry Pi
  Imager.
- `ultraos-hw-rpi`: Raspberry Pi's kernel, firmware and Mesa from its apt
  repository.
- The first-boot setup application.
- Speed and memory measured early: UltraCanvas draws with Cairo on the CPU
  into shared-memory buffers, so 4K and two screens are the test that matters.
- The Pi 5's default kernel uses 16K pages: test everything on it. No
  page-size assumption was found in UltraCanvas's own code; the bundled
  third-party libraries were not checked.

**Phase 4 - Snapdragon laptops.**

- One or two reference models chosen from the best-supported list at the time.
- `ultraos-hw-qcom`: a newer kernel than Debian stable carries, the device
  trees and the firmware handling for those models.
- A published per-model support table, not a general "Snapdragon support".

**Phase 5 - Apple Silicon** (M1 and M2 families first).

- An ULTRA OS image in an own catalogue for the Asahi installer, which runs
  from macOS; there is no ISO.
- `ultraos-hw-asahi`: the Asahi kernel, m1n1 and U-Boot, and the speaker
  safety daemon with its audio configuration - without them the speakers stay
  off.
- The 16K-page testing of phase 3 carries over.
- Debian against Fedora is decided again here; it is the one target where the
  answer may differ.

## 8. Risks

| Risk | Where | What to do |
|---|---|---|
| Global shortcuts on labwc: UltraDesktop's `Super+V` and Super tap use the GlobalShortcuts portal on Wayland, which the wlroots portal backend does not implement | Phase 1 | Settled: labwc's key bindings call `UltraDesktop --command <name>` |
| The Wayland status was stated two ways | Phase 1 - settled | Tested in the session on Debian 13: the window list, the virtual desktops and the reserved edges work; `UltraCanvasDesktopShell.md` was the outdated one and is corrected |
| Debian stable's labwc may predate the window-capture and workspace protocols UltraDesktop uses | Phase 1 | Settled for the workspaces: 0.8.3 has `ext-workspace-v1`. Pictures of covered windows (`ext-image-copy-capture-v1` for a window) it lacks, and 0.9.3 does too: the taskbar's previews wait for a labwc that has them |
| CPU rendering on a Raspberry Pi at high resolutions | Phase 3 | Measure before the application list grows |
| 16K-page kernels (Pi 5, Apple Silicon) | Phases 3, 5 | One test pass covers both |
| Windows applications on ARM: `UltraWinDesignProposal.md` plans Hangover for ARM64, and x86 emulation is fragile on 16K pages | All ARM phases | Leave UltraWin out of the ARM editions at first |
| Snapdragon support differs per laptop model (camera, audio, suspend) | Phase 4 | Reference models and a support table |

## 9. Open questions

- ~~Debian stable with backports, or Debian testing behind an own snapshot?~~
  Stable with backports (project owner, 2026-12-28).
- Which of the third-party parts become UltraCanvas applications: the sign-in
  screen (now greetd with nwg-hello), the lock screen (swaylock), the polkit
  agent (mate-polkit) and the terminal (foot)?
- Where the package repository is served from, and who holds its signing key
  (`Distro/keys/README.md`).
- How does a user update the system: a page in UOS-Settings over `apt`, or the
  command line for the first release?
- A mainstream browser beside UltraWeb in the first release?

## 10. Not verified

Stated from general knowledge, to be checked before work depends on them:

- ~~The labwc version in Debian stable and which protocols it offers.~~
  Checked 2026-12-28: 0.8.3, with layer shell, foreign toplevels, session
  lock, xdg-activation, idle-notify, screencopy and `ext-workspace-v1`.
- ~~Whether `xdg-desktop-portal-wlr` implements the GlobalShortcuts portal.~~
  Checked 2026-12-28: it does not.
- That Raspberry Pi OS ships labwc as its default compositor, and that the
  Pi 5's default kernel uses 16K pages.
- The names and current state of `rpi-image-gen`, the Asahi installer's
  catalogue format and the Asahi packages available for Debian.
- Which Snapdragon laptop models and which Apple chips are supported today.
- CachyOS having no ARM edition, and Canonical's terms for derivatives.

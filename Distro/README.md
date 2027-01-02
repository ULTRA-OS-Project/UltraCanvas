# ULTRA OS, the Linux distribution

What turns Debian into ULTRA OS. The plan and its reasons are in
[`Docs/Research/UltraOSDistroProposal.md`](../Docs/Research/UltraOSDistroProposal.md);
this page is how to build it and where things are.

ULTRA OS is **Debian 13 (trixie) with trixie-backports**, unchanged, and a
layer of ULTRA OS's own packages on top: UltraCanvas, UltraDesktop, the
programs of the suite, and the configuration that makes them one system. The
first edition is for PCs (x86-64, UEFI with or without Secure Boot, and BIOS);
arm64 follows on the same packages.

## What is where

| Folder | What it holds |
|---|---|
| `packages/ultracanvas/` | the packaging of the framework, UltraDesktop and the programs; its source is this whole repository |
| `packages/ultraos/` | the packages that hold configuration: session, branding, sign-in screen, installer, lists of packages |
| `image/` | what the installer image is made of (live-build) |
| `keys/` | the public signing key, once its owner has made it - see [its page](keys/README.md) |
| `scripts/` | the four steps below |
| `tests/` | `check-distro.py` (names, seconds), `session-test.sh` (the session without a screen), `boot-test.py` (the image in a virtual machine) |

## Building it

On Debian 13, or in a container of it (`docker run -it --privileged
-v "$PWD":/src -w /src debian:trixie`; the image needs `--privileged`, the
packages do not).

```bash
apt-get install -y git devscripts equivs ccache apt-utils live-build reprepro python3-pil
```

```bash
Distro/scripts/build-packages.sh --install-build-deps
```

The programs are compiled, which takes an hour or more on four cores the first
time; `ccache` and the
build tree in `dist/distro/build` make a second run short.
`build-packages.sh ultraos` builds only the configuration, in a minute.

```bash
sudo Distro/scripts/build-image.sh
```

The image is `dist/distro/image/ultraos-<version>-amd64.iso`, for a USB stick
or a virtual machine.

```bash
Distro/scripts/make-repository.sh --key <fingerprint>
```

makes the folder a web server hands out for updates. It needs
[the signing key](keys/README.md).

On any computer with Docker, `Distro/scripts/ci-job.sh <part>` does one of
these steps, or a test, in a bare Debian 13, exactly as the workflow
(`.github/workflows/distro.yml`) does; without a part it lists them.

On an existing Debian 13 with backports, the packages work without the image:
`apt install ./ultracanvas_*.deb ./ultracanvas-data_*.deb ./ultradesktop_*.deb
./ultraos-session_*.deb ./ultraos-branding_*.deb` adds "ULTRA OS" to the
sign-in screen beside the desktops that are there.

## The packages

| Package | What it brings |
|---|---|
| `ultracanvas`, `ultracanvas-data` | the framework's libraries and plug-ins; its media, languages and documentation |
| `ultradesktop` | UltraDesktop, UOS-Settings, UltraSnip, UltraClipboard, UltraNotifications, UltraToDo, UltraFeedback, ultramsg |
| `ultraos-apps-core`, `-media`, `-office`, `-internet`, `-security`, `-ai`, `-home`, `-dev` | the programs, by what they are for; `packages/ultracanvas/programs.txt` says which is where |
| `ultraos-apps` | all of them except `-dev` |
| `ultraos-session` | the session: labwc with UltraDesktop, key bindings, window frames, lock screen, portals, default programs |
| `ultraos-greeter` | the sign-in screen: greetd with nwg-hello |
| `ultraos-branding` | `/etc/os-release`, logo, wallpapers, boot menu, boot picture |
| `ultraos-base` | the base system, and which packages come from the backports: the kernel, its firmware and Mesa |
| `ultraos-desktop` | everything a desktop computer has: this one is ULTRA OS |
| `ultraos-hw-pc` | kernel, firmware and drivers of a PC |
| `ultraos-installer` | Calamares set up for ULTRA OS; only on the live medium |
| `ultraos-archive-keyring` | the repository's key and address; built once the key exists |

The programs share one private folder, `/usr/lib/ultraos`, with links in
`/usr/bin`: they look for their media, their plug-ins and each other relative
to themselves, as in the portable archive. A new program goes into
`programs.txt`, or `check-distro.py` fails.

**Versions.** The programs' packages have the framework's version, the
others and the image ULTRA OS's own, from the first line of
[`Docs/UltraOSDistro/CHANGELOG.md`](../Docs/UltraOSDistro/CHANGELOG.md); both
with the commit after it (`0.1.0+202612281746.1a2b3c4d5`).

## The session

```
greetd -> /usr/libexec/ultraos/greeter (nwg-hello)
       -> /usr/bin/ultraos-session          the environment, then the compositor
          -> labwc -C /etc/xdg/ultraos/labwc
             -> /usr/libexec/ultraos/session-start
                -> ultraos-session.target (systemd user units)
                   ultradesktop.service           UltraDesktop --shell
                   ultraos-lock.service           swayidle, swaylock
                   ultraos-polkit-agent.service   mate-polkit
                   xdg-desktop-autostart.target   /etc/xdg/autostart
```

- **Keys.** Under Wayland only the compositor hears every key, so the
  shortcuts are in `session/labwc/rc.xml` and ask the running desktop:
  `UltraDesktop --command applications`. Super opens the applications, Super+V
  the clipboard, Super+Shift+S or Print a screenshot, Super+L locks, Super+1
  to 4 change the desktop.
- **One user's own compositor settings**: copy `/etc/xdg/ultraos/labwc` to
  `~/.config/ultraos/labwc`.
- **Locking**: UltraDesktop asks logind to lock, and `lock-listener` does it;
  the desktop itself dims the screen and suspends an idle computer.
- **The camera's switch** in UltraDesktop's bar needs no password:
  `session/udev/70-ultraos-camera-switch.rules` gives the switch of every USB
  camera (`authorized` in sysfs) to the group `video`. The installer puts the
  first user into that group; for another one, `sudo adduser <name> video` and
  a new sign-in do it, and until then the desktop asks for the password.
- **In a virtual machine without 3D** the compositor draws in 2D
  (`WLR_RENDERER=pixman`, chosen by `libexec/compositor-environment` after
  asking `eglinfo`): Mesa's software 3D shows pictures before they are finished.
- **Virtual desktops** in UltraDesktop's bar need labwc 0.8.3 (the protocol
  `ext-workspace-v1`), which is the version trixie has.

What is not ULTRA OS's own yet: the sign-in screen, the lock screen, the
password question of polkit and the terminal (`foot`).

## The boot loader and Secure Boot

Secure Boot accepts Debian's signed shim, GRUB and kernel, so ULTRA OS uses
them unchanged. The signed GRUB has the folder `EFI/debian` built in; the
installer and `grub-install` therefore keep that folder name, and only the
menu says ULTRA OS (`branding/grub/ultraos.cfg`).

The installer makes `/boot` a partition of its own that is never encrypted;
the rest can be LUKS2, and the boot picture asks for its password once.

## Tests

```bash
python3 Distro/tests/check-distro.py
```

looks up every name the packaging uses in the rest of the repository; it takes
seconds and needs nothing.

```bash
Distro/tests/repository-test.sh dist/distro/packages
```

signs a repository with a throwaway key and reads it with apt.

```bash
Distro/tests/session-test.sh
```

starts the installed session without a screen, presses Super and looks at the
pictures; `--build <build tree>` does it with a build tree instead.

```bash
Distro/tests/boot-test.py --firmware secure-boot dist/distro/image/ultraos-*.iso
```

starts the image in a virtual machine and waits for the desktop;
`--entry install` waits for the installer, `--disk <file>` gives the machine a
disk to install on, and without an image it starts from that disk. It keeps
pictures of the screen and the journal's warnings.
Without KVM it emulates an Ivy Bridge processor, and slowly: 5 minutes to the
desktop, 25 for an installation.

`.github/workflows/distro.yml` runs the first two on every change of `Distro/`.
The suite's packages, the session and the image take hours; it makes and tests
them when asked to: *Run workflow*, or the label `distro:image` on a pull
request.

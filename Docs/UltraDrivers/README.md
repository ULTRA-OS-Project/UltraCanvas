# UltraDrivers

Installs what a Linux computer lacks to play videos, print and scan. It shows
what works here already, names what is missing, and installs it from the
system's own package source after asking for the administrator's password.

Source: [`Apps/UltraDrivers/`](../../Apps/UltraDrivers/). Changelog:
[`CHANGELOG.md`](CHANGELOG.md).

## The pages

**Videos.** Each kind of video with its file endings: *plays*, or the decoder
that is missing, with an Install button. *Install all* adds everything that is
missing at once and says how much there is to download. What is installed serves
every program that plays videos with GStreamer, not only those of ULTRA OS. A
video that is open has to be opened again. The Install button in the
[video player](../UltraCanvas/UltraCanvasVideo.md) opens this page.

**Printers and scanners.** What is connected by USB, and the printers that are
set up already:

| It says | The button |
|---|---|
| ready | *Test page* prints one |
| works without a driver | none needed |
| the driver is here, not set up | *Set up* adds the printer; the first one becomes the printer programs use |
| a driver is missing | *Install* |
| no free driver exists, or it needs a file from the maker | *Maker's website* opens it |

Connect a device, switch it on, and press *Look again*. Printers and scanners
on the network are not listed: most need no driver, and programs find them on
their own.

**All drivers.** Every printer and scanner driver of the package source, by
maker, also for a device that is not connected now.

## Command line

```bash
UltraDrivers --videos     # the window on the videos (the default)
UltraDrivers --devices    # on the printers and scanners
UltraDrivers --drivers    # on the list of all drivers
UltraDrivers --list       # what was found, as text, without a window
```

## What it can and cannot install

- It installs with apt, so on Debian and the systems made from it: Ubuntu, Linux
  Mint, ULTRA OS. On any other Linux it still says what is missing. It is not
  built for Windows, macOS, Android and iOS, which bring codecs and drivers in
  their own way.
- Only free software from the package source the system has already. It adds no
  other source and downloads nothing from a maker's website.
- It never removes a package, and leaves configuration files you changed as they
  are.
- Graphics, Wi-Fi and other hardware drivers are not its job.

## How it works

- The videos come from `CheckMediaFormats()`, which asks GStreamer.
- The devices come from `/sys/bus/usb`, CUPS (`lpstat`, `lpinfo`) and the list of
  scanners SANE knows. A printer's driver is found by comparing its name with
  the models CUPS offers.
- Everything that needs the administrator is one small script,
  `media/UltraDrivers/ultradrivers-helper`, started through `pkexec`. It knows
  two commands, *install* and *printer*, and refuses any package that is not a
  codec or a printer or scanner driver.
- `Apps/UltraDrivers/org.ultraos.ultradrivers.policy` is what the password window
  says. The `.deb` packages install it; a portable copy is asked for in the
  system's own words.

## Tests

`UltraDriversTests` covers the reading of what the tools print, the choice of a
driver for a printer, the judging of made-up devices, and the script with
stand-ins for apt and CUPS.

# UltraDrivers

Installs what a Linux computer lacks to play videos and audio, print and scan. It shows
what works here already, names what is missing, and installs it from the
system's own package source after asking for the administrator's password.

Source: [`Apps/UltraDrivers/`](../../Apps/UltraDrivers/). Changelog:
[`CHANGELOG.md`](CHANGELOG.md).

## The pages

A symbol in front of every entry says how things stand:

| Symbol | It says |
|---|---|
| green tick | works |
| orange arrow | something is missing that can be installed or set up here, or CUPS is not running |
| red cross | nothing known here helps |
| grey ring | not installed, and nothing connected asks for it |

**Videos.** Nineteen kinds of video with their file endings: *plays*, or the
decoder that is missing, with an Install button. *Install all* adds everything
that is missing at once and says how much there is to download. What is installed
serves every program that plays videos with GStreamer, not only those of ULTRA
OS. A video that is open has to be opened again. The Install button in the
[video player](../UltraCanvas/UltraCanvasVideo.md) opens this page.

**Audio.** The same for 21 kinds of audio file. UltraViewer and the other
programs of ULTRA OS open all of them once they say *plays*. The Install button in
the [audio player](../UltraCanvas/UltraCanvasAudio.md) opens this page.

**Printers and scanners.** What is connected by USB, and the printers that are
set up already:

| It says | The button |
|---|---|
| ready | *Test page* prints one |
| works without a driver | none needed |
| the driver is here, not set up | *Set up* adds the printer; the first one becomes the printer programs use |
| a driver is missing | *Install* |
| no free driver exists, or it needs a file from the maker | *Maker's website* opens it |

A printer's entry also says which languages it understands (PostScript, PCL,
PDF, ESC/P ...), which the printer reports itself, and how a page gets to it.

Connect a device, switch it on, and press *Look again*. Printers and scanners
on the network are not listed: most need no driver, and programs find them on
their own.

**Find a driver.** Type a maker or a model - "hl2030" finds the Brother HL-2030
- for any printer, connected or not. Each entry says:

- **Understands:** PostScript 3, PCL 6, a language of its maker ...
- **Prints through:** how a page gets there. CUPS, the printing system, sends
  PostScript and PDF as they are to a printer that understands them (*CUPS
  (PostScript)*, *CUPS (PDF)*). For the others something turns the page into the
  printer's language: *CUPS + Ghostscript*, *CUPS + Gutenprint*, *CUPS + HPLIP*
  and so on. Behind it, how well that works: fully, mostly, in part.
- **The driver:** installed, or the package, with an Install button.

The answers come from two lists of [OpenPrinting](https://openprinting.github.io/):

- **Printers with a driver,** some 6000, also very old ones, in the package
  `foomatic-db`. ULTRA OS has it; elsewhere the page offers to install it. It
  goes up to early 2023. Printers it leaves out are found when CUPS has a driver
  for them.
- **Printers that need none,** some 13,000, also the newest: they know AirPrint
  or IPP Everywhere. No package has this list, so the page fetches it from
  `openprinting.github.io` when it is opened, once a month at most, and keeps it
  in `~/.cache/UltraCanvas/printers`. Nothing typed into the search and nothing
  about the person is sent. Without a network the last copy is used, or the page
  goes without.

A printer on both lists needs no driver on the network; with a USB cable it may
need the one named.

**All drivers.** Every printer and scanner driver of the package source, by
maker, also for a device that is not connected now.

## Command line

```bash
UltraDrivers --videos     # the window on the videos (the default)
UltraDrivers --audio      # on the audio files
UltraDrivers --devices    # on the printers and scanners
UltraDrivers --find hl2030   # on the search for a printer's driver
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

- The videos and audio files come from `CheckMediaFormats()`, which asks GStreamer.
- The devices come from `/sys/bus/usb`, CUPS (`lpstat`, `lpinfo`) and the list of
  scanners SANE knows. A printer's driver is found by comparing its name with
  the models CUPS offers.
- `engine/PrinterList` reads OpenPrinting's list from
  `/usr/share/foomatic/db/source` and joins it with the models CUPS offers. The
  list is under the GPL, so it is read from its package and not carried along.
  Which package has a driver OpenPrinting names is a table of our own
  (`WayOfDriver`); checked against CUPS with every package installed, it was
  right for 91 of 100 printers, and most of the others are listed under the
  name of their series.
- `engine/DriverlessList` fetches, keeps and reads the list of printers that need
  no driver, and joins it with the others.
- Drivers that need a program no system has any more, above all HP's old
  `hpijs`, are left out, though CUPS still offers them.
- Everything that needs the administrator is one small script,
  `media/UltraDrivers/ultradrivers-helper`, started through `pkexec`. It knows
  two commands, *install* and *printer*, and refuses any package that is not a
  codec or a printer or scanner driver.
- `Apps/UltraDrivers/org.ultraos.ultradrivers.policy` is what the password window
  says. The `.deb` packages install it; a portable copy is asked for in the
  system's own words.

## Tests

`UltraDriversTests` covers the reading of what the tools print, the choice of a
driver for a printer, the judging of made-up devices, the list of printers and
the search in it, and the script with stand-ins for apt and CUPS.

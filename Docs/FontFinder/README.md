# FontFinder

FontFinder offers openly licensed fonts that are not installed on this
computer yet. You can try each one with your own words and install it for
yourself with one click. The fonts come from the ULTRA OS font mirror
(`Server/FontMirror`), a copy of the Google Fonts collection on our own
server. Only fonts under the SIL Open Font License, the Apache License 2.0
or the Ubuntu Font Licence are on it. The font list is signed, and
FontFinder checks every file it downloads against the list.

## Contents

- [Using it](#using-it)
- [Trying a font](#trying-a-font)
- [Installing and removing](#installing-and-removing)
- [The font list](#the-font-list)
- [Where things are kept](#where-things-are-kept)
- [Command line](#command-line)
- [Building](#building)

## Using it

| Part | What it does |
|---|---|
| *All fonts* (left) | every family on the list |
| *Categories* | serif, sans serif, display, handwriting or monospace families only |
| *Installed* | the families on this computer, with their count; the ones FontFinder installed can be removed here |
| *Script* | families that cover one writing system (Latin, Cyrillic, Greek, Arabic and so on), the most common first |
| *Order* | by name, or the newest families first |
| *Variable* | only variable fonts: one file covers every weight |
| *Hide installed* | leaves out the families already on this computer |
| The search field (top right) | finds families by name or designer |
| The sample field | your own text, shown in every font that can be drawn here; empty, each family shows its own name |
| The slider | the sample's size, 12 to 96 px |

Each family is a card. It has the name, the category, the number of styles
(or *Variable*), the sample, an *Installed* mark when the family is on this
computer, and an *Install* or *Remove* button. The cards share the window's
width in columns of at least 280 px. The first 60 are shown; *Show 60 more*
under them adds the next.

A family that cannot be drawn here yet shows its name as a picture, drawn
by the mirror (its *preview*) and tinted to the theme's text colour.

## Trying a font

A click on a card opens the family's page on the right. FontFinder
downloads the regular style into its cache and draws your sample text in
it, in the weights the family has (light, regular, bold, extra bold, and
italic when there is one), and the alphabet. Nothing is installed: the font
is only known to FontFinder while it runs. The page also gives the
designers, the download size, the licence, the scripts and the family's
description. *Read the licence* shows the licence text from the mirror.

## Installing and removing

*Install* downloads every file of the family, checks each against the
signed list, and installs it for you alone, with
`UltraCanvasUserFonts` (`Docs/UltraCanvas/UltraCanvasUserFonts.md`). No
administrator password is needed. Other programs see the font when they
next read the font list; most do so at their next start.

| Platform | Where the font goes |
|---|---|
| Linux, BSD | `~/.local/share/fonts` (`$XDG_DATA_HOME/fonts`) |
| Windows 10 1809 and later | `%LOCALAPPDATA%\Microsoft\Windows\Fonts`, registered for the user |
| macOS | `~/Library/Fonts` |

If a file fails, the files of that family already installed are taken out
again, so a family is installed whole or not at all. When the list has a
newer version of a family FontFinder installed, *Update* replaces it.

*Remove* asks first, then uninstalls the files FontFinder installed. It
never touches a font that something else installed: those show *Installed*
without a button. FontFinder keeps its own record of what it installed
(`installed.json`, below). A file deleted by hand is dropped from that
record at the next start.

Installing is not available where the platform has no per-user font folder
the program can write: in a Flatpak or a Snap, in an MSIX package, in the
macOS App Sandbox, or on Windows before 1809. FontFinder then says so on
the family's page, and trying a font still works.

## The font list

The list (`catalog.json`) and its signature (`catalog.json.sig`, Ed25519)
come from the mirror. FontFinder accepts the list only when one of the
public keys it trusts signed it. Those keys are compiled in from
`Apps/FontFinder/keys/*.pub` (see the README there). A list signed by no
trusted key is refused with a message, and so is a list made for a newer
FontFinder. A family on the list with a broken entry is left out; the rest
are shown.

At start FontFinder shows the list it downloaded last time, at once, and
asks the server for a newer one in the background (with an ETag, so an
unchanged list costs a few hundred bytes). Without the network the last
list stays, with a notice that says from which day it is, and *Try again*.

Several servers can be named (the build's `FONTFINDER_SERVERS`, the
settings file's `sources`, `--mirror`): FontFinder takes the first that
answers. A server can be a folder too, or a `file://` address: a mirror the
builder wrote on this computer.

## Where things are kept

| What | Where |
|---|---|
| The settings: sample text, size, order, script, the two switches, extra `sources` | `settings.json` in FontFinder's data folder (`UltraCanvasDataFolder("FontFinder")`) |
| What FontFinder installed: each family's id, version and files with their SHA-256 | `installed.json` in the same folder |
| The list, its signature and when it was fetched; the previews, licences and tried fonts | FontFinder's cache folder (`DiskCache::Directory("FontFinder")`), `mirror/` under it; with `--mirror`, a `command-line` folder of its own |

The cache can be deleted at any time; FontFinder downloads what it needs
again.

## Command line

```bash
FontFinder --mirror ~/fontmirror-test --trust-key 889feda6d71c44e0d9c0e0957d7e482b2aedd6105247e409ac287dfb038ae3cd
```

| Option | Meaning |
|---|---|
| `--mirror <URL or folder>` | try this mirror before the built-in servers (repeatable) |
| `--trust-key <hex>` | also accept a list signed with this public key, 64 hex digits (repeatable) |
| `-h`, `--help` | the options |
| `-v`, `--version` | the version |

One copy runs per user: a second start brings the running window forward.

A test mirror for the command above:

```bash
cd Server/FontMirror && python3 -m fontmirror keygen > key.txt
```

```bash
FONTMIRROR_SIGNING_SEED=… python3 -m fontmirror build --source ~/google-fonts --family manrope --out ~/fontmirror-test
```

## Building

`BUILD_FONTFINDER`, on by default for the desktop platforms. It needs
UltraCrypt with libsodium (the signature) and UltraNet (the downloads);
without them the application is skipped with a message. The CMake cache
variable `FONTFINDER_SERVERS` holds the built-in servers, separated by
semicolons; the default is `https://fonts.ultraos.eu/v1`.

The parts without a window are the library `FontFinderCore`
(`Apps/FontFinder/core`): the list and its checks, the mirror client, the
installer, the filters and the settings. `Tests/FontFinderTests.cpp` (with
`BUILD_TESTS`) checks them against a small signed mirror built in the test.
It covers the refused lists, a folder mirror and an HTTP one with its 304,
and installing and removing on Linux into a temporary `XDG_DATA_HOME`.

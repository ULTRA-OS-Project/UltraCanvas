#!/usr/bin/env python3
"""Turn the Windows dist/ folder into an MSIX package layout.

package-win.sh builds dist/: every application's .exe beside one shared set of
DLLs, plus Resources/, lib/, Plugins/ and data/. This script copies that folder
into a package layout and adds what an MSIX needs on top of it:

  AppxManifest.xml   the package identity, and one <Application> - one Start
                     menu entry - for every application in dist/
  Assets/            the Start menu, taskbar and Store logos, rendered from
                     media/appicon/ with ImageMagick

It also writes a second, small folder (--pri-root) holding only the manifest
and Assets/, for makepri to index. package-win-msix.sh runs makepri there,
copies the resources.pri it makes into the layout, and packs the layout with
makeappx. This script runs no Windows SDK tool itself, so it runs (and is
checked) on Linux too.

One package for the whole suite, the way dist/ and the macOS suite folder are
one: the applications share hundreds of DLLs, and a package per
application would carry its own copy of all of them.

Which programs get a Start menu entry follows the rule the installer's Start
menu follows (scripts/build-windows-installer.sh), so the two list the same
applications: a desktop entry (Apps/*/*.desktop) makes one, and so does a GUI
program without one. A new application needs nothing here.

--app <Program> is the one exception to the single package: an application
published in the Microsoft Store as a product of its own (UltraTexter). The
layout then holds that program and what it loads - its DLLs by the import
tables (scripts/pe_imports.py), the plug-ins, the run-time modules, the media
the framework reads - and the manifest has its one Start menu entry.
"""

import argparse
import glob
import os
import re
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET
from dataclasses import dataclass, field
from typing import Dict, List, Optional, Tuple

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# scripts/pe_imports.py, beside this file: a checker that loads this script by
# its path (check_notification_activators.py) has no scripts/ on its path.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe_imports  # noqa: E402

# The Publisher suffix that lets Windows 11 install a package that is not
# signed (Add-AppxPackage -AllowUnsigned, from an elevated PowerShell). For
# testing only; Microsoft documents it as "Create an unsigned MSIX package".
UNSIGNED_PUBLISHER_OID = "OID.2.25.311729368913984317654407730594956997722=1"


@dataclass
class FileTypes:
    """A group of file types an application opens (Explorer's "Open with")."""
    name: str                 # lower case [-_.a-z0-9]; unique in the package
    display_name: str
    extensions: List[str]


@dataclass
class App:
    exe: str                  # file name in dist/, without .exe
    display_name: str         # Start menu name
    icon: str                 # path of the PNG the logos are rendered from
    description: str          # its desktop entry's Comment=; "" without one
    file_types: List[FileTypes] = field(default_factory=list)
    notification_id: str = ""   # its UltraMessage application ID, when it has a toast activator
    hidden: bool = False        # no Start menu entry: a companion in the package of one application

    @property
    def app_id(self) -> str:
        # Application Id: letters and digits, starting with a letter
        # (ST_AsciiWindowsId); "UOS-Settings" would not be one.
        return re.sub(r"[^A-Za-z0-9]", "", self.exe)


# Windows refuses a package that claims one of its reserved file types
# (.bat, .cmd, .js, .ps1, .reg, .vbs, ... - the ones that run code when
# opened), so those are not here even where Texter edits them.
TEXT_TYPES = FileTypes("ultracanvas.text", "Text and source code", [
    ".txt", ".text", ".log", ".md", ".markdown", ".ini", ".cfg", ".conf",
    ".json", ".xml", ".yaml", ".yml", ".toml", ".csv",
    ".c", ".h", ".cpp", ".hpp", ".cc", ".cxx", ".hxx", ".m", ".mm",
    ".py", ".ts", ".java", ".cs", ".rs", ".go", ".sh",
    ".cmake", ".css", ".html", ".htm",
])

MEDIA_TYPES = FileTypes("ultracanvas.media", "Images, video, audio and documents", [
    ".png", ".jpg", ".jpeg", ".gif", ".bmp", ".tif", ".tiff", ".webp",
    ".heic", ".heif", ".avif", ".ico", ".tga", ".psd", ".svg",
    ".mp4", ".mov", ".mkv", ".webm", ".avi",
    ".mp3", ".wav", ".flac", ".ogg", ".opus", ".m4a",
    ".pdf", ".epub", ".ucd",
    ".pptx", ".ppsx", ".odp", ".ppt", ".pps",
])

# Explorer's "Open with", by program. A package declares file types by
# extension, where a desktop entry's MimeType= names MIME types, so these are
# written out here; Texter and UltraViewer are the two package-macos.sh
# declares document types for. An extension may be claimed once.
FILE_TYPES = {
    "Texter": [TEXT_TYPES],
    "UltraViewer": [MEDIA_TYPES],
}

# The applications that take the clicks on their own toasts
# (UltraCanvas::RegisterNotificationActivator), by program, with the
# application ID they register under. Outside a package that call writes the
# activator under HKEY_CURRENT_USER; a packaged application's activator is
# read from the manifest instead (windows.comServer for the class,
# windows.toastNotificationActivation for the toasts), and the call only serves
# it. The CLSID is derived from the ID exactly as the call derives it
# (notification_activator_class_id). scripts/check_notification_activators.py
# fails when an application under Apps/ registers an activator without a row
# here, so a click on its toast cannot be lost in the package.
NOTIFICATION_ACTIVATORS = {
    "UltraMail": "org.ultraos.ultramail",
    "UltraToDo": "org.ultraos.ultratodo",
    "UltraFeedback": "org.ultraos.ultrafeedback",
    "ChatCube": "org.ultraos.chatcube",
    "ultrastoreadmin": "org.ultraos.ultrastoreadmin",   # never in the public package; the check pairs it with its folder
}
# The argument Windows starts the program with for a click; the program sees
# it (UltraCanvas::IsNotificationActivationArgument) and opens no file for it.
NOTIFICATION_ACTIVATION_ARGUMENT = "-ToastActivated"


def notification_activator_class_id(app_id: str) -> str:
    """UltraCanvas::NotificationActivatorClassId (UltraCanvasNotificationActivation.h),
    byte for byte, without the braces: the CLSID the application registers and
    the manifest has to name. Two FNV-1a 64-bit hashes of one text, laid out
    as a version 5 UUID."""
    text = ("UltraCanvas notification activator:" + app_id).encode("utf-8")

    def fnv(seed: int) -> int:
        value = seed
        for byte in text:
            value ^= byte
            value = (value * 1099511628211) & 0xFFFFFFFFFFFFFFFF
        return value

    high, low = fnv(1469598103934665603), fnv(0x9E3779B97F4A7C15)
    raw = bytearray(high.to_bytes(8, "big") + low.to_bytes(8, "big"))
    raw[6] = (raw[6] & 0x0F) | 0x50   # version 5
    raw[8] = (raw[8] & 0x3F) | 0x80   # RFC 4122 variant
    h = raw.hex().upper()
    return f"{h[0:8]}-{h[8:12]}-{h[12:16]}-{h[16:20]}-{h[20:32]}"

# Who gets a Start menu entry. The rule is build-windows-installer.sh's (its
# "THE START MENU"), so the installer and the package list the same
# applications:
#   - a program with a desktop entry (Apps/*/*.desktop, which the Linux menus
#     read too), named as the entry names it, described by its Comment= and
#     drawn with its Icon= from media/appicon/;
#   - a GUI-subsystem program without one, under its own name;
#   - never a console program without one (ultramsg, videofx): that is a
#     command-line tool. Nor a console companion (<App>.com): the entry
#     starts the .exe.
# Every .exe ships in the package either way; one without an entry just has
# nothing in the Start menu that starts it.
#
# Not applications, as for the installer: UltraCanvasShellGuard is what
# sign-in starts when UltraDesktop runs instead of Explorer. UltraDesktop
# itself is one, as in the installer: from the package it cannot take the
# Windows desktop's place (its switches are HKEY_CURRENT_USER values, which a
# package keeps to itself), and it says so where the switch would be
# (UltraCanvasDesktopShell::GetSystemDesktopSwitchUnavailableReason).
NOT_APPLICATIONS = {"UltraCanvasShellGuard"}


def pe_subsystem(path: str) -> int:
    """The PE header's Subsystem: 2 = Windows GUI, 3 = console, 0 = no PE.

    At the same offset in PE32 and PE32+: the optional header starts 24
    bytes after "PE\\0\\0", and Subsystem is 68 bytes into it.
    """
    try:
        with open(path, "rb") as f:
            data = f.read(4096)
    except OSError:
        return 0
    if len(data) < 64 or data[:2] != b"MZ":
        return 0
    pe = int.from_bytes(data[60:64], "little")
    if pe + 94 > len(data) or data[pe:pe + 4] != b"PE\0\0":
        return 0
    return int.from_bytes(data[pe + 92:pe + 94], "little")


def read_desktop_entries(repo_root: str) -> Dict[str, Dict[str, str]]:
    """Apps/*/*.desktop by program name (lower case): Name, Comment, Icon.

    Only the [Desktop Entry] group: the actions after it ("New Window") have
    a Name= of their own.
    """
    entries = {}
    for path in sorted(glob.glob(os.path.join(repo_root, "Apps", "*", "*.desktop"))):
        fields = {}
        group = ""
        with open(path, encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if line.startswith("["):
                    group = line
                elif group == "[Desktop Entry]" and "=" in line:
                    key, _, value = line.partition("=")
                    fields.setdefault(key.strip(), value.strip())
        exec_line = fields.get("Exec", "").split()
        if not exec_line:
            continue
        program = os.path.basename(exec_line[0])
        entries[program.lower()] = fields
    return entries


def embedded_icons(repo_root: str) -> Dict[str, str]:
    """The icon CMake embeds in each target (ultracanvas_embed_app_icon)."""
    icons = {}
    pattern = re.compile(r"ultracanvas_embed_app_icon\(\s*(\S+)\s+\"[^\"]*/media/appicon/([^\"/]+)\"")
    files = [os.path.join(repo_root, "CMakeLists.txt")]
    files += glob.glob(os.path.join(repo_root, "Apps", "*", "CMakeLists.txt"))
    for path in files:
        with open(path, encoding="utf-8") as f:
            for target, icon in pattern.findall(f.read()):
                icons[target.lower()] = icon
    return icons


def find_apps(dist: str, repo_root: str) -> List[App]:
    appicon_dir = os.path.join(repo_root, "media", "appicon")
    entries = read_desktop_entries(repo_root)
    cmake_icons = embedded_icons(repo_root)
    apps = []
    for exe_path in sorted(glob.glob(os.path.join(dist, "*.exe"))):
        exe = os.path.splitext(os.path.basename(exe_path))[0]
        if exe in NOT_APPLICATIONS:
            continue
        entry = entries.get(exe.lower())
        if entry is None and pe_subsystem(exe_path) != 2:
            continue                # a command-line tool
        name = (entry or {}).get("Name") or exe
        description = (entry or {}).get("Comment") or ""
        # The entry's icon, else one named after the program, else the one
        # CMake embeds in it (UltraCanvasDemo's is Demo.png), else the suite's.
        candidates = []
        if entry and entry.get("Icon"):
            candidates.append(entry["Icon"] + ".png")
        candidates += [exe + ".png", cmake_icons.get(exe.lower(), ""), "UltraCanvas.png"]
        icon = next(os.path.join(appicon_dir, c) for c in candidates
                    if c and os.path.isfile(os.path.join(appicon_dir, c)))
        apps.append(App(exe, name, icon, description, FILE_TYPES.get(exe, []),
                        NOTIFICATION_ACTIVATORS.get(exe, "")))
    return apps


# dist/ files that do not belong in the package. uc-diagnose starts an .exe
# from its own folder, which a packaged application's folder
# (C:\Program Files\WindowsApps\...) does not allow.
EXCLUDED_FILES = {"uc-diagnose.bat", "uc-diagnose.ps1"}

# Names makeappx writes itself; a file of that name in the layout is an error.
RESERVED_NAMES = {"appxmanifest.xml", "appxblockmap.xml", "appxsignature.p7x",
                  "[content_types].xml", "appxmetadata", "resources.pri"}

# Square44x44Logo is the icon of the Start menu's list, the taskbar, the
# title bar and Explorer. The targetsize-* files are drawn at exactly that
# size; the altform-unplated ones are drawn without the accent-coloured plate
# behind them, which is how a desktop application's icon should look. The
# scale-* files serve the 100% to 400% display scales.
TARGET_SIZES = [16, 20, 24, 32, 40, 48, 64, 256]
SCALES = [100, 150, 200, 400]

# makepri's configuration: MakePri.exe createconfig's default, less its
# <packaging> element. With that element makepri splits the index into
# resources.pri plus resources.scale-200.pri and the like (resource packs for
# a bundle), and the logos' scale variants would not be in the one file the
# package carries.
PRI_CONFIG = """<?xml version="1.0" encoding="utf-8"?>
<resources targetOsVersion="10.0.0" majorVersion="1">
  <index root="\\" startIndexAt="\\">
    <default>
      <qualifier name="Language" value="en-US"/>
      <qualifier name="Contrast" value="standard"/>
      <qualifier name="Scale" value="100"/>
      <qualifier name="HomeRegion" value="001"/>
      <qualifier name="TargetSize" value="256"/>
      <qualifier name="LayoutDirection" value="LTR"/>
      <qualifier name="Theme" value="dark"/>
      <qualifier name="AlternateForm" value=""/>
      <qualifier name="DXFeatureLevel" value="DX9"/>
      <qualifier name="Configuration" value=""/>
      <qualifier name="DeviceFamily" value="Universal"/>
      <qualifier name="Custom" value=""/>
    </default>
    <indexer-config type="folder" foldernameAsQualifier="true" filenameAsQualifier="true" qualifierDelimiter="."/>
  </index>
</resources>
"""


def fail(message: str) -> None:
    print(f"Error: {message}", file=sys.stderr)
    sys.exit(1)


def msix_version(version: str) -> str:
    """x.y.z (the changelog's) -> x.y.z.0, MSIX's four-part version; x.y
    (Texter's) -> x.y.0.0.

    The Store requires the fourth part to be 0; it reserves it.
    """
    parts = version.split(".")
    if len(parts) in (2, 3):
        parts += ["0"] * (4 - len(parts))
    if len(parts) != 4 or not all(p.isdigit() and int(p) <= 65535 for p in parts):
        fail(f"version '{version}' is not x.y or x.y.z with each part 0..65535")
    return ".".join(str(int(p)) for p in parts)


def find_imagemagick(explicit: Optional[str]) -> List[str]:
    if explicit:
        return [explicit]
    for name in ("magick", "convert"):
        path = shutil.which(name)
        # Windows has its own convert.exe (FAT to NTFS); it is not this one.
        if path and not (name == "convert" and "system32" in path.lower()):
            return [path]
    fail("ImageMagick (magick or convert) is needed to render the logos")
    return []


def render_pngs(magick: List[str], source: str,
                outputs: List[Tuple[str, int, float]]) -> None:
    """Render `source` centred on transparent squares, one per output.

    Each output is (path, size, fill): `fill` is the share of the square the
    icon may take. The icons are not all square (UltraCanvas.png is
    945x1024), so they are fitted, not stretched. One ImageMagick run per
    icon, not per file: process start-up is what costs on Windows.
    """
    cmd = magick + [source, "-strip", "-background", "none"]
    for path, size, fill in outputs:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        inner = max(1, round(size * fill))
        cmd += ["(", "+clone", "-resize", f"{inner}x{inner}",
                "-gravity", "center", "-extent", f"{size}x{size}",
                "-write", f"PNG32:{path}", "+delete", ")"]
    cmd += ["null:"]
    result = subprocess.run(cmd, capture_output=True, text=True)
    missing = [path for path, _, _ in outputs if not os.path.isfile(path)]
    if result.returncode != 0 or missing:
        fail(f"could not render the logos from {source}: "
             f"{result.stderr.strip() or ', '.join(missing)}")


def render_app_assets(magick: List[str], icon: str, folder: str) -> None:
    """Square150x150Logo and Square44x44Logo for one application."""
    outputs = []
    for scale in SCALES:
        # The 150 tile keeps a margin around the icon, as Start draws it.
        outputs.append((os.path.join(folder, f"Square150x150Logo.scale-{scale}.png"),
                        150 * scale // 100, 0.66))
        outputs.append((os.path.join(folder, f"Square44x44Logo.scale-{scale}.png"),
                        44 * scale // 100, 1.0))
    for size in TARGET_SIZES:
        for qualifier in (f"targetsize-{size}", f"targetsize-{size}_altform-unplated"):
            outputs.append((os.path.join(folder, f"Square44x44Logo.{qualifier}.png"),
                            size, 1.0))
    render_pngs(magick, icon, outputs)


def render_package_assets(magick: List[str], icon: str, assets: str) -> None:
    """StoreLogo: the package's own logo (App Installer, Settings > Apps)."""
    render_pngs(magick, icon, [
        (os.path.join(assets, f"StoreLogo.scale-{scale}.png"), 50 * scale // 100, 1.0)
        for scale in SCALES])


def copy_dist(dist: str, layout: str) -> None:
    if os.path.exists(layout):
        shutil.rmtree(layout)

    def ignore(directory: str, names: List[str]) -> List[str]:
        if os.path.abspath(directory) != os.path.abspath(dist):
            return []
        return [n for n in names if n in EXCLUDED_FILES]

    shutil.copytree(dist, layout, ignore=ignore)
    for name in os.listdir(layout):
        if name.lower() in RESERVED_NAMES or name.lower() == "assets":
            fail(f"dist/ already holds '{name}', a name the package layout "
                 "uses itself")


# ── One application on its own (--app) ──────────────────────────────────────
#
# What the package of one application holds besides its .exe, the way
# scripts/package-store-app.sh cuts an application out of dist/ for UltraStore:
#   - the DLLs its import table reaches inside dist/, and theirs in turn;
#   - every plug-in family under Plugins/ (an application finds them beside
#     its .exe) but one that belongs to another application, with theirs;
#   - lib/ and etc/: the modules libraries open at run time, which no import
#     table names - the LaTeX module, libvips' loaders, libheif's codecs,
#     ImageMagick's coders and their configuration - with theirs;
#   - the media the framework and the application read (APP_MEDIA), not the
#     demo's samples, videos and 3D scenes - but for the demo itself, which
#     shows them, with its documentation and source pages (APP_RESOURCES);
#   - cacert.pem (HTTPS) and UltraCanvas-Package.ini (which build this is).
#   - the companions (scripts/companion_programs.txt): the programs of the
#     suite every application starts by name, beside its .exe where
#     LaunchProgram looks first - UltraFeedback, behind "Report a problem",
#     which the package left out, so the entry answered "UltraFeedback could
#     not be started". Each that is an application of the suite is one of the
#     package's too, hidden from the Start menu (AppListEntry="none"): an
#     application of its own, LaunchProgram starts it as that application
#     (UltraCanvasDesktopShell, LaunchPackageProgram), under its own
#     AppUserModelID, and its toast activator is declared with it - started
#     as a plain process it ran under the application that started it, its
#     toasts headed with that one's name, and a click on one after it quit
#     reached no activator. Not in the package for the Microsoft Store
#     (--store): Partner Center refuses any <Application> with
#     AppListEntry="none", beside a visible one too ("specifies a headless
#     app"), unless Microsoft gave the product the HeadlessAppBypass waiver.
#     There a companion is only a file, and starts as that plain process.
# Not the other programs: an application that starts another one of the suite
# (UltraDesktop its applications, UOS-Settings the tools) does not find it in
# a package of its own.

# The media folders (Resources/media/<name>): the UI's typeface and the other
# bundled fonts, the widget icons, the application icons, media/lib (the
# default window icon and the cursors), the translations, the emoji fonts,
# the MicroTeX fonts of the LaTeX module, and media/docs (the logos the About
# windows show).
APP_MEDIA = ["fonts", "icons", "appicon", "lib", "locale", "emoji", "microtex", "docs"]

# What an application reads under Resources/ beyond APP_MEDIA, by the
# program's name: folders, copied whole. The demo's pages show the samples
# under media/, the documentation under Docs/ and the page's own source
# ("View Source"); without these its package opened to empty pages.
# UltraTexter's Info > Changes opens its own changelog,
# Resources/Docs/Texter/CHANGELOG.md; without that folder the entry opened
# nothing in the package of UltraTexter alone. test_make_msix_layout.py holds
# each list against the paths the application's sources name.
APP_RESOURCES = {
    "UltraCanvasDemo": ["media", "Docs", "DemoApp"],
    "Texter": ["Docs/Texter"],
}

# A plug-in family only its own application loads, by the program's name:
# ChatCube's network providers and TDLib, some tens of megabytes.
PLUGIN_FAMILY_OWNER = {"UltraIM": "ChatCube"}

APP_FILES = ["cacert.pem", "UltraCanvas-Package.ini"]

# The notices of the bundled libraries and fonts, which go with every copy: a
# dist/ without them is not packaged.
NOTICES = "THIRD_PARTY_LICENSES.md"
APP_MODULE_FOLDERS = ["lib", "etc"]

COMPANION_LIST = os.path.join(REPO_ROOT, "scripts", "companion_programs.txt")


def companion_programs(exe: str) -> List[str]:
    """scripts/companion_programs.txt: the programs carried beside `exe`."""
    names = []
    with open(COMPANION_LIST, encoding="utf-8") as f:
        for line in f:
            words = line.split("#", 1)[0].split()
            if words and words[0] != exe:
                names.append(words[0])
    return names


def copy_app(dist: str, layout: str, exe: str, companions: List[str]) -> int:
    """The package layout of one application: `exe`, the `companions` beside
    it, and what they load, out of dist/. Returns how many DLLs the import
    tables brought along."""
    if os.path.exists(layout):
        shutil.rmtree(layout)
    os.makedirs(layout)
    for companion in companions:
        if not os.path.isfile(os.path.join(dist, companion + ".exe")):
            fail(f"{dist}/ has no {companion}.exe, which a package of one application carries "
                 f"beside it (scripts/companion_programs.txt: the applications start it by name) - "
                 f"build {companion} and run package-win.sh again")

    # The program, and its console companion where it has one
    # (cmake/UltraCanvasWindowsGuiApp.cmake); then the companions, likewise.
    roots = []
    for program in [exe] + companions:
        for name in (program + ".exe", program + ".com"):
            if os.path.isfile(os.path.join(dist, name)):
                shutil.copy2(os.path.join(dist, name), os.path.join(layout, name))
                roots.append(os.path.join(layout, name))

    plugins = os.path.join(dist, "Plugins")
    if os.path.isdir(plugins):
        for family in sorted(os.listdir(plugins)):
            if PLUGIN_FAMILY_OWNER.get(family, exe) != exe:
                continue
            shutil.copytree(os.path.join(plugins, family),
                            os.path.join(layout, "Plugins", family))
    for folder in APP_MODULE_FOLDERS:
        if os.path.isdir(os.path.join(dist, folder)):
            shutil.copytree(os.path.join(dist, folder), os.path.join(layout, folder))
    for name in APP_FILES:
        if os.path.isfile(os.path.join(dist, name)):
            shutil.copy2(os.path.join(dist, name), os.path.join(layout, name))
    if not os.path.isfile(os.path.join(dist, NOTICES)):
        fail(f"{dist}/ has no {NOTICES}, which every package carries - run package-win.sh again")
    shutil.copy2(os.path.join(dist, NOTICES), os.path.join(layout, NOTICES))
    resources = APP_RESOURCES.get(exe, [])
    for name in resources:
        source = os.path.join(dist, "Resources", name)
        if not os.path.isdir(source):
            fail(f"{source} is not there, which {exe} shows - run package-win.sh again")
        shutil.copytree(source, os.path.join(layout, "Resources", name))
    for name in APP_MEDIA:
        if "media" in resources:
            break   # copied whole above
        source = os.path.join(dist, "Resources", "media", name)
        if os.path.isdir(source):
            shutil.copytree(source, os.path.join(layout, "Resources", "media", name))
        else:
            print(f"  Warning: {source} is not in dist/")

    # The plug-ins and the run-time modules are loaded by name at run time,
    # so they are roots of the closure like the program itself.
    for folder in ["Plugins"] + APP_MODULE_FOLDERS:
        for directory, _, names in os.walk(os.path.join(layout, folder)):
            roots += [os.path.join(directory, n) for n in sorted(names)
                      if n.lower().endswith(".dll")]

    # One closure over all the roots (pe_imports.closure starts from one and
    # would copy the shared DLLs again for each of some 140 modules): every
    # DLL an import names that dist/ carries beside the programs, and theirs
    # in turn. Windows' own are not in dist/ and stay the system's.
    carried = {n.lower(): n for n in os.listdir(dist) if n.lower().endswith(".dll")}
    copied = set()
    queue = list(roots)
    while queue:
        current = queue.pop()
        for name in pe_imports.imports(current):
            actual = carried.get(name.lower())
            if actual is None or actual.lower() in copied:
                continue
            copied.add(actual.lower())
            shutil.copy2(os.path.join(dist, actual), os.path.join(layout, actual))
            queue.append(os.path.join(layout, actual))
    if not copied:
        fail(f"no DLL of {exe}.exe found in {dist}/ - the import tables were not read")
    return len(copied)


def add_companions(apps: List[App], everything: List[App], companions: List[str]) -> None:
    """With --app: each companion that is an application of the suite joins
    `apps` hidden from the Start menu, with its toast activator."""
    for companion in companions:
        found = next((app for app in everything if app.exe == companion), None)
        if found is not None:
            found.hidden = True
            apps.append(found)


def build_manifest(apps: List[App], identity_name: str, publisher: str,
                   publisher_display_name: str, display_name: str,
                   description: str, version: str, arch: str,
                   min_version: str, max_version_tested: str,
                   allow_elevation: bool = False) -> ET.ElementTree:
    ns = {
        "": "http://schemas.microsoft.com/appx/manifest/foundation/windows10",
        "uap": "http://schemas.microsoft.com/appx/manifest/uap/windows10",
        "uap3": "http://schemas.microsoft.com/appx/manifest/uap/windows10/3",
        "com": "http://schemas.microsoft.com/appx/manifest/com/windows10",
        "desktop": "http://schemas.microsoft.com/appx/manifest/desktop/windows10",
        "rescap": "http://schemas.microsoft.com/appx/manifest/foundation/windows10/restrictedcapabilities",
    }
    for prefix, uri in ns.items():
        ET.register_namespace(prefix, uri)

    def q(tag: str) -> str:
        prefix, _, local = tag.rpartition(":")
        return f"{{{ns[prefix]}}}{local}"

    package = ET.Element(q("Package"))
    ET.SubElement(package, q("Identity"), {
        "Name": identity_name,
        "Publisher": publisher,
        "Version": version,
        "ProcessorArchitecture": arch,
    })
    properties = ET.SubElement(package, q("Properties"))
    ET.SubElement(properties, q("DisplayName")).text = display_name
    ET.SubElement(properties, q("PublisherDisplayName")).text = publisher_display_name
    ET.SubElement(properties, q("Description")).text = description
    ET.SubElement(properties, q("Logo")).text = "Assets\\StoreLogo.png"

    dependencies = ET.SubElement(package, q("Dependencies"))
    ET.SubElement(dependencies, q("TargetDeviceFamily"), {
        "Name": "Windows.Desktop",
        "MinVersion": min_version,
        "MaxVersionTested": max_version_tested,
    })
    resources = ET.SubElement(package, q("Resources"))
    ET.SubElement(resources, q("Resource"), {"Language": "en-us"})

    applications = ET.SubElement(package, q("Applications"))
    for app in apps:
        application = ET.SubElement(applications, q("Application"), {
            "Id": app.app_id,
            "Executable": f"{app.exe}.exe",
            "EntryPoint": "Windows.FullTrustApplication",
        })
        visual = {
            "DisplayName": app.display_name,
            "Description": app.description,
            "BackgroundColor": "transparent",
            "Square150x150Logo": f"Assets\\{app.app_id}\\Square150x150Logo.png",
            "Square44x44Logo": f"Assets\\{app.app_id}\\Square44x44Logo.png",
        }
        if app.hidden:
            # In the package, started by its application, not from Start.
            visual["AppListEntry"] = "none"
        ET.SubElement(application, q("uap:VisualElements"), visual)
        extensions = None
        if app.file_types or app.notification_id:
            extensions = ET.SubElement(application, q("Extensions"))
        if app.notification_id:
            # The toasts' activator: Windows starts this program with the
            # argument for a click when it is not running, and hands the click
            # to the class it serves (UltraCanvasWindowsNotificationActivation.cpp).
            class_id = notification_activator_class_id(app.notification_id)
            com = ET.SubElement(extensions, q("com:Extension"), {"Category": "windows.comServer"})
            server = ET.SubElement(ET.SubElement(com, q("com:ComServer")), q("com:ExeServer"), {
                "Executable": f"{app.exe}.exe",
                "Arguments": NOTIFICATION_ACTIVATION_ARGUMENT,
                "DisplayName": f"{app.display_name} notification activator"})
            ET.SubElement(server, q("com:Class"), {
                "Id": class_id, "DisplayName": f"{app.display_name} notification activator"})
            toast = ET.SubElement(extensions, q("desktop:Extension"), {
                "Category": "windows.toastNotificationActivation"})
            ET.SubElement(toast, q("desktop:ToastNotificationActivation"), {"ToastActivatorCLSID": class_id})
        if app.file_types:
            for types in app.file_types:
                extension = ET.SubElement(extensions, q("uap:Extension"), {
                    "Category": "windows.fileTypeAssociation"})
                # A packaged desktop application is started with the file as
                # its first argument, as from a double-click without a package.
                association = ET.SubElement(extension, q("uap3:FileTypeAssociation"), {
                    "Name": types.name,
                    "Parameters": "\"%1\""})
                ET.SubElement(association, q("uap:DisplayName")).text = types.display_name
                supported = ET.SubElement(association, q("uap:SupportedFileTypes"))
                for ext in types.extensions:
                    ET.SubElement(supported, q("uap:FileType")).text = ext

    capabilities = ET.SubElement(package, q("Capabilities"))
    # Every application here is a plain Win32 program, not a sandboxed UWP
    # one. runFullTrust is a restricted capability: a Store submission says
    # why it needs it (it is a desktop application).
    ET.SubElement(capabilities, q("rescap:Capability"), {"Name": "runFullTrust"})
    if allow_elevation:
        # UltraFiler's "Delete as administrator" restarts the program elevated,
        # which Windows allows a packaged program only with this capability.
        # Without it UltraCanvasElevatedFileOperations::IsAvailable() is false
        # in the package and the command is not offered. The Store grants it
        # only on request, so it is off unless asked for (sideloaded and
        # enterprise packages).
        ET.SubElement(capabilities, q("rescap:Capability"), {"Name": "allowElevation"})

    # IgnorableNamespaces may name only prefixes the manifest declares, and
    # ElementTree declares only those an element uses: the package of an
    # application without a toast activator (Texter on its own) has no com:
    # or desktop: element, and makeappx refuses it for naming them ("The
    # package contains an XML prefix that is not defined", 0x80080204).
    used = {element.tag[1:].partition("}")[0] for element in package.iter()}
    package.set("IgnorableNamespaces",
                " ".join(prefix for prefix, uri in ns.items() if prefix and uri in used))

    ET.indent(package, space="  ")
    return ET.ElementTree(package)


def check_unique(apps: List[App]) -> None:
    seen = {}
    for app in apps:
        if not re.fullmatch(r"[A-Za-z][A-Za-z0-9]*", app.app_id) or len(app.app_id) > 64:
            fail(f"'{app.exe}' gives no valid Application Id ('{app.app_id}')")
        other = seen.setdefault(app.app_id.lower(), app.exe)
        if other != app.exe:
            fail(f"'{app.exe}' and '{other}' give the same Application Id")
    names = [t.name for app in apps for t in app.file_types]
    if len(names) != len(set(names)):
        fail("two file type groups share a name")
    extensions = [e for app in apps for t in app.file_types for e in t.extensions]
    duplicates = sorted({e for e in extensions if extensions.count(e) > 1})
    if duplicates:
        fail(f"file types claimed twice: {', '.join(duplicates)}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--dist", default="dist", help="package-win.sh's output folder")
    parser.add_argument("--layout", required=True, help="package layout to create (replaced)")
    parser.add_argument("--pri-root", required=True,
                        help="folder to create for makepri: the manifest and Assets/ only")
    parser.add_argument("--pri-config", required=True,
                        help="makepri configuration file to write (outside --pri-root)")
    parser.add_argument("--version", required=True, help="x.y.z, from the changelog")
    parser.add_argument("--arch", required=True, choices=["x64", "arm64", "x86"])
    parser.add_argument("--identity-name", required=True)
    parser.add_argument("--publisher", required=True,
                        help="the signing certificate's subject, or Partner Center's")
    parser.add_argument("--publisher-display-name", required=True)
    parser.add_argument("--app", metavar="PROGRAM",
                        help="package this one application on its own (its .exe name in dist/, "
                             "without .exe: Texter) instead of the whole suite")
    parser.add_argument("--app-display-name",
                        help="with --app: the application's Start menu name, where the package "
                             "names it otherwise than the suite does (UltraTexter)")
    parser.add_argument("--display-name",
                        help="the package's name (default: UltraCanvas; with --app, the "
                             "application's). The Store wants a name reserved in Partner Center")
    parser.add_argument("--description",
                        help="the package's description (default: the suite's; with --app, "
                             "the application's)")
    parser.add_argument("--allow-elevation", action="store_true",
                        help="declare the restricted capability allowElevation, so UltraFiler's "
                             "'Delete as administrator' works from the package (the Store grants "
                             "it only on request)")
    parser.add_argument("--store", action="store_true",
                        help="the package goes to the Microsoft Store, which refuses an "
                             "application hidden from the Start menu: with --app, a companion "
                             "(UltraFeedback) is only a file of the package, not an application")
    parser.add_argument("--unsigned-test", action="store_true",
                        help=f"add {UNSIGNED_PUBLISHER_OID} to the Publisher, so Windows 11 "
                             "installs the unsigned package with Add-AppxPackage -AllowUnsigned")
    # 1903 (18362): the first Windows that honours the UTF-8 code page the
    # applications' manifests ask for - before it, a file handed over by the
    # package's file types arrives in the ANSI code page.
    parser.add_argument("--min-version", default="10.0.18362.0")
    parser.add_argument("--max-version-tested", default="10.0.26100.0")
    parser.add_argument("--package-icon",
                        help="file in media/appicon/ for the package's StoreLogo "
                             "(default: UltraCanvas.png; with --app, the application's icon)")
    parser.add_argument("--imagemagick", help="path to magick/convert")
    args = parser.parse_args()

    if not os.path.isdir(args.dist):
        fail(f"{args.dist}/ not found - run package-win.sh first")
    if not re.fullmatch(r"[-.A-Za-z0-9]{3,50}", args.identity_name):
        fail(f"identity name '{args.identity_name}' must be 3-50 letters, digits, '.' or '-'")
    publisher = args.publisher.strip()
    if not publisher.startswith("CN="):
        fail(f"publisher '{publisher}' must be a certificate subject (CN=...)")
    if args.unsigned_test and UNSIGNED_PUBLISHER_OID not in publisher:
        publisher = f"{publisher}, {UNSIGNED_PUBLISHER_OID}"
    version = msix_version(args.version)

    apps = find_apps(args.dist, REPO_ROOT)
    if not apps:
        fail(f"no application in {args.dist}/ - nothing for the Start menu")
    if args.app:
        everything = apps
        apps = [app for app in everything if app.exe == args.app]
        if not apps:
            fail(f"{args.app}.exe is not an application in {args.dist}/ "
                 "(a GUI program, or one with a desktop entry)")
        if args.app_display_name:
            apps[0].display_name = args.app_display_name
        if not args.store:
            add_companions(apps, everything, companion_programs(args.app))
    elif args.app_display_name:
        fail("--app-display-name names the application of --app")
    for app in apps:
        if not app.description:
            app.description = (f"{app.display_name}, an UltraCanvas application" if args.app
                               else f"{app.display_name}, part of UltraCanvas")
    check_unique(apps)

    appicon_dir = os.path.join(REPO_ROOT, "media", "appicon")
    if args.app:
        display_name = args.display_name or apps[0].display_name
        description = args.description or apps[0].description
        package_icon = (os.path.join(appicon_dir, args.package_icon) if args.package_icon
                        else apps[0].icon)
        print(f"Copying {args.app} and what it loads from {args.dist}/ to {args.layout}/")
        companions = companion_programs(args.app)
        count = copy_app(args.dist, args.layout, args.app, companions)
        for companion in companions:
            print(f"  Beside it: {companion}.exe")
        print(f"  {count} DLLs by the import tables")
    else:
        display_name = args.display_name or "UltraCanvas"
        description = args.description or ("UltraCanvas applications: editors, viewers, mail, "
                                           "file management and utilities")
        package_icon = os.path.join(appicon_dir, args.package_icon or "UltraCanvas.png")
        print(f"Copying {args.dist}/ to {args.layout}/")
        copy_dist(args.dist, args.layout)

    magick = find_imagemagick(args.imagemagick)
    assets = os.path.join(args.layout, "Assets")
    if not os.path.isfile(package_icon):
        fail(f"package icon {package_icon} not found")
    render_package_assets(magick, package_icon, assets)
    for app in apps:
        render_app_assets(magick, app.icon, os.path.join(assets, app.app_id))
        print(f"  {app.display_name}: {app.exe}.exe, Id {app.app_id}, "
              f"icon {os.path.basename(app.icon)}"
              + (", not in the Start menu" if app.hidden else "")
              + (f", toast activator {app.notification_id}" if app.notification_id else ""))

    manifest = build_manifest(
        apps, args.identity_name, publisher, args.publisher_display_name,
        display_name, description, version, args.arch,
        args.min_version, args.max_version_tested, args.allow_elevation)
    manifest_path = os.path.join(args.layout, "AppxManifest.xml")
    manifest.write(manifest_path, encoding="utf-8", xml_declaration=True)

    # makepri indexes everything under the folder it is given, and folder
    # names such as "en" or "scale-100" are read as qualifiers - so it gets a
    # folder of its own with only what the resources.pri is about.
    if os.path.exists(args.pri_root):
        shutil.rmtree(args.pri_root)
    shutil.copytree(assets, os.path.join(args.pri_root, "Assets"))
    shutil.copy2(manifest_path, os.path.join(args.pri_root, "AppxManifest.xml"))
    with open(args.pri_config, "w", encoding="utf-8", newline="\r\n") as config:
        config.write(PRI_CONFIG)

    print(f"Wrote {manifest_path}: {len(apps)} applications, version {version}, "
          f"{args.arch}, publisher '{publisher}'")


if __name__ == "__main__":
    main()

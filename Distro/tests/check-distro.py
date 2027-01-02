#!/usr/bin/env python3
"""Checks what Distro/ says against the rest of the repository.

Fast, and needs nothing built: every name in the packaging that has to exist
somewhere else - a program, its menu entry and icon, a package, a helper
script, a command the desktop knows - is looked up there. CI runs it on every
change; run it by hand with no arguments.
"""
import re
import sys
import xml.dom.minidom
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent.parent
DISTRO = REPO / "Distro"
SUITE = DISTRO / "packages" / "ultracanvas"
SYSTEM = DISTRO / "packages" / "ultraos"
problems = []


def problem(text):
    problems.append(text)


def read(path):
    return path.read_text(encoding="utf-8")


def packages_of(control):
    return set(re.findall(r"^Package: (\S+)$", read(control), re.M))


def check_programs():
    """programs.txt names what package-linux.sh packages, each in a real package."""
    script = read(REPO / "package-linux.sh")
    portable = set()
    for block in re.findall(r"^APPS\+?=\(([^)]*)\)", script, re.M):
        portable.update(block.split())
    if len(portable) < 20:
        problem("package-linux.sh: its APPS list was not found; this check reads it")
    known = packages_of(SUITE / "debian" / "control")
    mapped = {}
    for number, line in enumerate(read(SUITE / "programs.txt").splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        package, _, program = line.partition(" ")
        if program in mapped:
            problem(f"programs.txt:{number}: {program} is listed twice")
        mapped[program] = package
        if package not in known:
            problem(f"programs.txt:{number}: debian/control has no package {package}")
    for name in sorted(portable - set(mapped)):
        problem(f"{name} is in package-linux.sh and in no package: add it to Distro/packages/ultracanvas/programs.txt")
    for name in sorted(set(mapped) - portable):
        problem(f"{name} is in programs.txt but not in package-linux.sh")

    entries = {}
    for entry in REPO.glob("Apps/*/*.desktop"):
        text = read(entry)
        program = re.search(r"^TryExec=(\S+)$", text, re.M)
        icon = re.search(r"^Icon=(\S+)$", text, re.M)
        if program:
            entries[program.group(1)] = (entry, icon.group(1) if icon else "")
    for program in sorted(mapped):
        if program == "ultramsg":
            continue  # a command line, without a menu entry
        if program not in entries:
            problem(f"{program}: no Apps/*/*.desktop with TryExec={program}")
            continue
        entry, icon = entries[program]
        if not (REPO / "media" / "appicon" / f"{icon}.png").is_file():
            problem(f"{entry.relative_to(REPO)}: its icon media/appicon/{icon}.png does not exist")
    return entries


def check_default_programs(entries):
    """Every program of the default list says itself that it opens the type."""
    opens = {}
    for entry, _ in entries.values():
        types = re.search(r"^MimeType=(.*)$", read(entry), re.M)
        opens[entry.name] = set(types.group(1).strip(";").split(";")) if types else set()
    for number, line in enumerate(read(SYSTEM / "session" / "ultraos-mimeapps.list").splitlines(), 1):
        if not line or line[0] in "#[":
            continue
        kind, _, entry = line.partition("=")
        if entry not in opens:
            problem(f"ultraos-mimeapps.list:{number}: {entry} is in no Apps/ folder")
        elif kind not in opens[entry]:
            problem(f"ultraos-mimeapps.list:{number}: {entry} does not list {kind}")


def check_key_bindings():
    """The commands the compositor sends are the ones the desktop knows."""
    source = read(REPO / "Apps" / "UltraDesktop" / "ui" / "UltraDesktopWindow.cpp")
    names = re.search(r"kCommands\[\] = \{([^}]*)\}", source)
    known = set(re.findall(r'"([a-z]+)"', names.group(1))) if names else set()
    if not known:
        problem("UltraDesktopWindow::IsCommand: its list of commands was not found; this check reads it")
    used = set(re.findall(r"UltraDesktop --command ([\w-]+)", read(SYSTEM / "session" / "labwc" / "rc.xml")))
    for name in sorted(used - known):
        problem(f"labwc/rc.xml: UltraDesktop has no command {name}")


def check_helpers():
    """A helper that is started exists, is executable and is installed."""
    rules = read(SYSTEM / "debian" / "rules")
    found = {}
    for folder in ("session/libexec", "installer/helpers"):
        for path in (SYSTEM / folder).iterdir():
            found[path.name] = path
    for path in sorted(SYSTEM.rglob("*")):
        if not path.is_file() or path.suffix in (".png", ".jpg"):
            continue
        for name in re.findall(r'(?:/usr/libexec/ultraos|\$libexec)/([\w-]+)', read(path)):
            if name not in found:
                problem(f"{path.relative_to(REPO)}: no helper {name} in session/libexec or installer/helpers")
    for name, path in sorted(found.items()):
        sourced = name == "compositor-environment"
        if path.stat().st_mode & 0o100 == 0 and not sourced:
            problem(f"{path.relative_to(REPO)} is not executable")
        if path.parent.name == "libexec" and f"session/libexec/{name}" not in rules:
            problem(f"{path.relative_to(REPO)}: debian/rules does not install it")


def check_device_rules():
    """A udev rule gives a device to a group the installer puts the user into."""
    groups = set(re.findall(r"\{ name: (\w+),", read(SYSTEM / "installer" / "modules" / "users.conf")))
    if not groups:
        problem("installer/modules/users.conf: its groups were not found; this check reads them")
    for path in sorted((SYSTEM / "session" / "udev").glob("*.rules")):
        text = "\n".join(line for line in read(path).splitlines() if not line.startswith("#"))
        for name in re.findall(r'chgrp (\w+)|GROUP="(\w+)"', text):
            group = name[0] or name[1]
            if group not in groups:
                problem(f"{path.relative_to(REPO)}: the installer puts nobody into the group {group}")
    if "session/udev/*.rules" not in read(SYSTEM / "debian" / "rules"):
        problem("debian/rules does not install session/udev/*.rules")


def check_packages():
    """What one package depends on is Debian's or is built here."""
    ours = packages_of(SUITE / "debian" / "control") | packages_of(SYSTEM / "debian" / "control")
    ours |= packages_of(SYSTEM / "keyring" / "control")
    wanted = {}
    files = [SUITE / "debian" / "control", SYSTEM / "debian" / "control", SYSTEM / "keyring" / "control"]
    files += sorted((DISTRO / "image" / "config" / "package-lists").iterdir())
    for path in files:
        text = "\n".join(line for line in read(path).splitlines() if not line.startswith("#"))
        for name in re.findall(r"(?<![\w./-])(ultra(?:os|canvas|desktop)[a-z-]*)(?![\w./])", text):
            wanted.setdefault(name.rstrip("-"), path)
    for name, path in sorted(wanted.items()):
        if name not in ours and name not in ("ultraos", "ultracanvas"):
            problem(f"{path.relative_to(REPO)}: names the package {name}, which nothing here builds")


def check_syntax():
    for path in sorted(SYSTEM.rglob("*.xml")):
        try:
            xml.dom.minidom.parse(str(path))
        except Exception as error:  # noqa: BLE001 - whatever the parser says is the finding
            problem(f"{path.relative_to(REPO)}: {error}")
    try:
        import yaml
    except ImportError:
        print("note: python3-yaml is not installed; the installer's files were not parsed")
        return
    settings = yaml.safe_load(read(SYSTEM / "installer" / "settings.conf"))
    instances = {f"{i['module']}@{i['id']}": i["config"] for i in settings["instances"]}
    for config in instances.values():
        if not (SYSTEM / "installer" / "modules" / config).is_file():
            problem(f"installer/settings.conf: no installer/modules/{config}")
    for phase in settings["sequence"]:
        for step in [s for steps in phase.values() for s in steps]:
            if "@" in step and step not in instances:
                problem(f"installer/settings.conf: {step} is not among its instances")
    for path in sorted((SYSTEM / "installer" / "modules").glob("*.conf")):
        try:
            yaml.safe_load(read(path))
        except yaml.YAMLError as error:
            problem(f"{path.relative_to(REPO)}: {error}")


def check_keys():
    """A secret key in the repository would be everybody's."""
    for path in DISTRO.rglob("*"):
        if path.is_file() and b"PRIVATE KEY BLOCK-----" in path.read_bytes() and path != Path(__file__).resolve():
            problem(f"{path.relative_to(REPO)} holds a secret key: it must never be committed")


def main():
    entries = check_programs()
    check_default_programs(entries)
    check_key_bindings()
    check_helpers()
    check_device_rules()
    check_packages()
    check_syntax()
    check_keys()
    for text in problems:
        print(text)
    print(f"check-distro: {len(problems)} problem(s)" if problems else "check-distro: clean")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Every menu icon a source names is a file of media/icons/menu/.

A menu entry draws its icon from a path, and a path to no file draws
nothing: the entry loses its icon without a word, and its label still lines
up behind an empty icon column. UltraFiler's context menu gave every entry
an icon (MenuIconPath) and its Extras submenu then had none; this check
keeps a misspelt or forgotten icon file from slipping in the same way.

A source is checked when it builds its menu icon paths from
`"media/icons/menu/"` (an app with its own icon folder - ArtCreator,
UltraPaint - builds them elsewhere and is skipped). In such a source these
name an icon:

- the literal argument of a `MenuIconPath("<name>")` call;
- the `"<name>.svg"` literal of an `addAction(Tr("<label>"), "<name>.svg",
  ...)` call - the filer context menu's helper, which wraps the name in
  MenuIconPath itself. (A tree node's `"<name>.svg"` after its label is an
  icon of media/icons/, not a menu icon, and is not read.)

    python3 scripts/check_menu_icons.py

Lists each missing icon and exits 1 when there are any. The analysis
(`named_icons`, `missing_icons`) is pure and tested in
scripts/tests/test_check_menu_icons.py.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ICON_DIR = ROOT / "media" / "icons" / "menu"
SOURCE_DIRS = ("Apps", "UltraCanvas")
MENU_FOLDER = '"media/icons/menu/"'

CALL = re.compile(r'MenuIconPath\(\s*"([^"]+)"\s*\)')
AFTER_LABEL = re.compile(r'\baddAction\(\s*Tr\(\s*"(?:[^"\\]|\\.)*"\s*\)\s*,\s*"([A-Za-z0-9_.-]+\.svg)"')


def named_icons(text):
    """(line, name) for every icon the source text names, in order."""
    if MENU_FOLDER not in text:
        return []
    found = []
    for pattern in (CALL, AFTER_LABEL):
        for m in pattern.finditer(text):
            found.append((text.count("\n", 0, m.start()) + 1, m.group(1)))
    return sorted(found)


def missing_icons(text, existing):
    """(line, name) for every named icon that is not in `existing`."""
    return [(line, name) for line, name in named_icons(text) if name not in existing]


def main():
    existing = {p.name for p in ICON_DIR.glob("*.svg")}
    findings = []
    for top in SOURCE_DIRS:
        for path in sorted((ROOT / top).rglob("*")):
            if path.suffix not in (".cpp", ".h") or not path.is_file():
                continue
            text = path.read_text(encoding="utf-8", errors="replace")
            for line, name in missing_icons(text, existing):
                findings.append(f"{path.relative_to(ROOT)}:{line}: menu icon "
                                f"\"{name}\" is not in media/icons/menu/")
    for f in findings:
        print(f)
    if findings:
        print(f"\n{len(findings)} menu icon(s) missing: add the file, or fix the name.")
        return 1
    print("Every menu icon named in the sources is in media/icons/menu/.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

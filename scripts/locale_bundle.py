#!/usr/bin/env python3
"""The translation catalogues one application needs, and nothing more.

media/locale/ holds every application's catalogues in every language (about
56 MB). An application reads only, for each language (UltraLocalisation.cpp):

  * Standard.json          - the framework's texts, which every program shows;
  * <App>.json             - its own;
  * base/<Base>.json       - each base set its catalogue names in "@bases".

A package that carries one application (an iOS or Android app, a store
package) carries those files alone, laid out as in media/locale, so the
loader finds them where it always looks. A suite package that installs many
applications side by side keeps the whole folder once.

    python3 scripts/locale_bundle.py --app ChatCube --out <bundle>/share/media/locale
    python3 scripts/locale_bundle.py --app UltraMail --set UltraFeedback --list
    python3 scripts/locale_bundle.py --app ChatCube --check <bundle>/share/media/locale

--app repeats for a companion program packaged with the application (one
that starts as an application of its own, with its own bases); --set adds a
set the way UltraLocalisation::AddSet does, whose bases the loader does not
read; the sets the applications add themselves are known (ADDED_SETS below)
and need no --set. --list prints the files, relative to media/locale. --check fails
when a package's locale folder holds a catalogue the applications do not
read, so a whole-folder copy cannot come back unseen.
"""

import argparse
import json
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LOCALE = ROOT / "media" / "locale"
STANDARD = "Standard"

# The sets an application adds with UltraLocalisation::AddSet before it
# starts, read after its own (Apps/<App>/main.cpp; the application's folder
# is its name without the hyphen). Packaged with it as --set would be;
# scripts/tests/test_locale_bundle.py fails when a main.cpp adds one not here.
ADDED_SETS = {
    "MobilePC": ["UltraDesktop", "UltraFiler", "UltraTexter", "UltraPaint", "ArtCreator"],
    "UOS-Settings": ["UltraDesktop"],
    "UltraAffiliates": ["UltraAccount"],
    "UltraAdminSupport": ["UltraAdminShared", "UltraFeedback", "UltraFeedbackAdmin"],
    "UltraFeedbackAdmin": ["UltraFeedback", "UltraAdminShared"],
    "UltraVerify": ["UltraAccount", "UltraAffiliates"],
}


def languages(locale: Path):
    return sorted(p.name for p in locale.iterdir() if p.is_dir())


def bases_of(locale: Path, name: str):
    """The "@bases" of a set's catalogue, in any language (the English one is
    the source; a translation names the same ones)."""
    found = []
    for lang in languages(locale):
        path = locale / lang / f"{name}.json"
        if not path.is_file():
            continue
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, ValueError) as err:
            sys.exit(f"locale_bundle: cannot read {path}: {err}")
        for base in data.get("@bases", []) if isinstance(data, dict) else []:
            if isinstance(base, str) and base not in found:
                found.append(base)
    return found


def needed_files(locale: Path, apps, sets=()):
    """Every catalogue the applications read, relative to the locale folder:
    each one's set and its bases, the sets added with AddSet (whose own bases
    the loader does not read, UltraLocalisation::Load), the standard set."""
    names = [STANDARD]
    added = [extra for app in apps for extra in ADDED_SETS.get(app, [])]
    for name in list(apps) + added + list(sets):
        if name not in names:
            names.append(name)
    bases = []
    for app in apps:
        for base in bases_of(locale, app):
            if base not in bases:
                bases.append(base)
    files = []
    for lang in languages(locale):
        for name in names:
            rel = Path(lang) / f"{name}.json"
            if (locale / rel).is_file():
                files.append(rel)
        for base in bases:
            rel = Path(lang) / "base" / f"{base}.json"
            if (locale / rel).is_file():
                files.append(rel)
    return files


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--app", action="append", required=True, dest="apps",
                        help="an application in the package, by its catalogue's name (Apps/<App>): "
                             "its set and its bases; repeat for a companion program")
    parser.add_argument("--set", action="append", default=[], dest="sets",
                        help="a set an application adds with UltraLocalisation::AddSet; repeatable")
    parser.add_argument("--locale", type=Path, default=LOCALE, help="the source folder (default: media/locale)")
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--out", type=Path, help="copy the files here, replacing what is there")
    mode.add_argument("--list", action="store_true", help="print the files, relative to the locale folder")
    mode.add_argument("--check", type=Path, help="fail if this locale folder holds a catalogue not needed")
    args = parser.parse_args(argv)

    sets = args.apps + [s for s in args.sets if s not in args.apps]
    for name in sets:
        if not (args.locale / "en" / f"{name}.json").is_file():
            print(f"locale_bundle: warning: no catalogue en/{name}.json; "
                  f"{name} shows the standard texts only", file=sys.stderr)
    files = needed_files(args.locale, args.apps, args.sets)

    if args.list:
        for rel in files:
            print(rel.as_posix())
        return 0

    if args.check:
        if not args.check.is_dir():
            print(f"locale_bundle: {args.check} is not a folder", file=sys.stderr)
            return 1
        wanted = {rel.as_posix() for rel in files}
        extra = sorted(p.relative_to(args.check).as_posix() for p in args.check.rglob("*.json")
                       if p.relative_to(args.check).as_posix() not in wanted)
        missing = sorted(w for w in wanted if not (args.check / w).is_file())
        shown = 10
        for rel in extra[:shown]:
            print(f"locale_bundle: {args.check}/{rel} is not read by {', '.join(sets)}", file=sys.stderr)
        for rel in missing[:shown]:
            print(f"locale_bundle: {args.check}/{rel} is missing", file=sys.stderr)
        if len(extra) > shown or len(missing) > shown:
            print(f"locale_bundle: ... {len(extra)} not read, {len(missing)} missing in all", file=sys.stderr)
        if extra or missing:
            print(f"locale_bundle: package the catalogues with "
                  f"'scripts/locale_bundle.py --app {args.apps[0]} ... --out <locale folder>'", file=sys.stderr)
            return 1
        print(f"locale_bundle: {args.check}: {len(files)} catalogues, only {', '.join(sets)}'s")
        return 0

    if args.out.exists():
        shutil.rmtree(args.out)
    size = 0
    for rel in files:
        dest = args.out / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(args.locale / rel, dest)
        size += dest.stat().st_size
    print(f"locale_bundle: {len(files)} catalogues for {', '.join(sets)} "
          f"({size / 1e6:.1f} MB) -> {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

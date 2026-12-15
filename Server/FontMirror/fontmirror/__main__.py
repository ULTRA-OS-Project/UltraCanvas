"""python3 -m fontmirror <command>

    fetch   check out google/fonts at the commit sources.json pins
    build   build or bring up to date a mirror folder from a checkout
    verify  check a mirror folder: its signature and every file's hash
    keygen  make a signing key: the seed (keep it secret) and its public half
"""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
from pathlib import Path

from . import build, previews
from .signing import SEED_ENVIRONMENT, SigningKey, load_signing_key

HERE = Path(__file__).resolve().parent.parent
SOURCES = HERE / "sources.json"
EXCLUDE = HERE / "exclude.txt"


def _pinned() -> dict:
    return json.loads(SOURCES.read_text(encoding="utf-8"))["google-fonts"]


def command_fetch(args) -> int:
    pinned = _pinned()
    commit = args.commit or pinned["commit"]
    dest = Path(args.dest)
    if not (dest / ".git").is_dir():
        # Blobs on demand: the history's trees only, then the one commit's files.
        subprocess.run(["git", "clone", "--filter=blob:none", "--no-checkout", pinned["url"], str(dest)], check=True)
    subprocess.run(["git", "-C", str(dest), "fetch", "--filter=blob:none", "origin", commit], check=True)
    subprocess.run(["git", "-C", str(dest), "checkout", "--detach", commit], check=True)
    print("google/fonts at %s in %s" % (commit, dest))
    return 0


def command_build(args) -> int:
    key = load_signing_key(args.seed_file)
    if not key and not args.unsigned:
        print("no signing key: set %s or give --seed-file (or --unsigned for a test build)"
              % SEED_ENVIRONMENT, file=sys.stderr)
        return 2
    with_previews = not args.no_previews
    if with_previews and not previews.available():
        print("Pillow is not installed: building without previews (pip install Pillow)", file=sys.stderr)
        with_previews = False
    options = build.BuildOptions(
        source=Path(args.source),
        out=Path(args.out),
        commit=args.commit or "",
        families=tuple(args.family or ()),
        exclude=build.read_exclude_file(Path(args.exclude) if args.exclude else EXCLUDE),
        with_previews=with_previews,
        signing_key=key,
        generated_at=args.generated_at or "",
        prune=args.prune,
    )
    try:
        report = build.build_mirror(options)
    except ValueError as error:
        print(error, file=sys.stderr)
        return 2
    summary = report.as_dict()
    if args.report:
        Path(args.report).write_text(json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print("%d families, %d files (%.1f MB), %d new, %d previews, %d pruned, %s; %d skipped"
          % (report.families, report.files, report.bytes / 1e6, report.new_files, report.previews,
             report.pruned, "signed" if report.signed else "UNSIGNED", len(report.skipped)))
    for folder, reason in report.skipped:
        print("  skipped %s: %s" % (folder, reason))
    return 0


def command_verify(args) -> int:
    problems = build.verify_mirror(Path(args.out), args.public_key)
    for problem in problems:
        print(problem)
    if not problems:
        print("ok")
    return 1 if problems else 0


def command_keygen(args) -> int:
    key = SigningKey.generate()
    print("seed (secret - %s):  %s" % (SEED_ENVIRONMENT, key.seed_hex))
    print("public key (FontFinder trusts it): %s" % key.public_hex)
    return 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(prog="fontmirror", description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)

    fetch = commands.add_parser("fetch", help="check out google/fonts at the pinned commit")
    fetch.add_argument("--dest", required=True, help="the checkout's folder")
    fetch.add_argument("--commit", help="another commit than sources.json's")
    fetch.set_defaults(run=command_fetch)

    make = commands.add_parser("build", help="build or update a mirror folder")
    make.add_argument("--source", required=True, help="a google/fonts checkout")
    make.add_argument("--out", required=True, help="the mirror folder")
    make.add_argument("--commit", help="the checkout's commit (read from git when left out)")
    make.add_argument("--family", action="append", help="build this folder alone (repeatable): playfairdisplay")
    make.add_argument("--exclude", help="an exclude file other than Server/FontMirror/exclude.txt")
    make.add_argument("--seed-file", help="the signing seed's file (else %s)" % SEED_ENVIRONMENT)
    make.add_argument("--unsigned", action="store_true", help="build without a signature (testing only)")
    make.add_argument("--no-previews", action="store_true", help="draw no previews")
    make.add_argument("--generated-at", help="the catalogue's date, ISO 8601 (else SOURCE_DATE_EPOCH or now)")
    make.add_argument("--prune", action="store_true", help="delete files the new catalogue no longer names")
    make.add_argument("--report", help="write the build's summary as JSON here")
    make.set_defaults(run=command_build)

    check = commands.add_parser("verify", help="check a mirror folder")
    check.add_argument("--out", required=True, help="the mirror folder")
    check.add_argument("--public-key", help="the public key the signature must match (hex)")
    check.set_defaults(run=command_verify)

    keygen = commands.add_parser("keygen", help="make a signing key")
    keygen.set_defaults(run=command_keygen)

    args = parser.parse_args(argv)
    return args.run(args)


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Keeps the repository's GitHub releases to the newest versions.

Every version of main becomes a GitHub release with about 1.5 GB of SDK and
UltraCanvasStart archives and Windows installers (build.yml's publish-sdk),
several a day. Nothing
removed the old ones: on 2026-12-27 there were 365 of them, 342 GB, and the
releases page was no help to anyone looking for the current one.

What stays:

- the newest five versions (--minor), 0.9.782 and the four before it;
- the newest two x.y.0 versions (--major), which begin a series: 0.10.0. They
  are counted on their own, so a series' first release outlives the hundreds
  of patches after it;
- the newest version with macOS archives (--also-with), when none of those has
  any. macOS is built after the release, for the newest version alone
  (build.yml, release-macos), so on a busy day five can follow without;
- everything that is not a published version: a release whose tag is not
  v<x>.<y>.<z>, such as `translation-models-r1` or `whisper-server-v1.9.0-r1`,
  whose files applications download at a fixed address, and any draft or
  pre-release, which a person made.

Only the release and its files go. The tag v<version> stays, so the commit of
every version can still be found, and so do the archives on the SDK website
(start.ultraos.eu/pub), which UltraCanvasStart downloads from.

A release is deleted only when enough newer ones are in the same listing, so
a listing that came back short deletes less, never something newer.

    python3 scripts/prune_releases.py --repo OWNER/NAME [--dry-run]

Needs the gh CLI with a token that may delete releases (GITHUB_TOKEN with
`contents: write`, as .github/workflows/release-prune.yml gives it). The plan
itself is pure (plan_deletions) and tested in
scripts/tests/test_prune_releases.py.
"""
import argparse
import json
import re
import subprocess
import sys
import time

KEEP_MINOR = 5
KEEP_MAJOR = 2
ALSO_WITH = "UltraCanvas-SDK-MacOS-"

_VERSION_TAG = re.compile(r"v(\d+)\.(\d+)\.(\d+)")


def version_of(release):
    """The version a release publishes as (x, y, z), or None for a release
    that is not a published version and is therefore never deleted."""
    if release.get("draft") or release.get("prerelease"):
        return None
    m = _VERSION_TAG.fullmatch(release["tag_name"])
    return tuple(int(part) for part in m.groups()) if m else None


def plan_deletions(releases, keep_minor=KEEP_MINOR, keep_major=KEEP_MAJOR, also_with=ALSO_WITH):
    """The releases to delete, oldest version first.

    `releases` are dicts with at least tag_name, draft and prerelease, and
    `assets`, the names of their files. By version, not by date: a repeated
    build can publish an older version after a newer one. The newest version
    with a file whose name begins with `also_with` stays as well.
    """
    versions = [(version_of(r), r) for r in releases]
    versions = sorted(((v, r) for v, r in versions if v is not None),
                      key=lambda entry: entry[0], reverse=True)
    majors = [entry for entry in versions if entry[0][2] == 0]
    minors = [entry for entry in versions if entry[0][2] != 0]
    has_file = [r for _, r in versions if any(a.startswith(also_with) for a in r.get("assets", ()))]
    old = [(v, r) for v, r in minors[keep_minor:] + majors[keep_major:] if r not in has_file[:1]]
    return [r for _, r in sorted(old, key=lambda entry: entry[0])]


def _gh(*args):
    return subprocess.run(["gh", *args], check=True, capture_output=True, text=True).stdout


def _list_releases(repo):
    out = _gh("api", "--paginate", f"repos/{repo}/releases?per_page=100", "--jq",
              ".[] | {id, tag_name, draft, prerelease, size: ([.assets[].size] | add // 0), "
              "assets: [.assets[].name]}")
    return [json.loads(line) for line in out.splitlines() if line.strip()]


def _count(text):
    number = int(text)
    if number < 1:
        raise argparse.ArgumentTypeError("at least 1 is kept")
    return number


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--repo", required=True, help="OWNER/NAME")
    parser.add_argument("--minor", type=_count, default=KEEP_MINOR,
                        help="how many of the newest versions stay (default %(default)s)")
    parser.add_argument("--major", type=_count, default=KEEP_MAJOR,
                        help="how many of the newest x.y.0 versions stay (default %(default)s)")
    parser.add_argument("--also-with", default=ALSO_WITH, metavar="NAME",
                        help="the newest version with a file of a name beginning so stays, too "
                             "(default %(default)s)")
    parser.add_argument("--pause", type=float, default=1.0,
                        help="seconds between two deletions; GitHub refuses a fast run of "
                             "changes (default %(default)s)")
    parser.add_argument("--dry-run", action="store_true", help="print the plan, delete nothing")
    args = parser.parse_args()

    releases = _list_releases(args.repo)
    plan = plan_deletions(releases, args.minor, args.major, args.also_with)
    going = {r["id"] for r in plan}
    print(f"{len(releases)} releases, {sum(r['size'] for r in releases) / 1e9:.1f} GB; "
          f"{len(plan)} to delete, {sum(r['size'] for r in plan) / 1e9:.1f} GB")
    print("staying: " + ", ".join(r["tag_name"] for r in releases if r["id"] not in going))

    failures = 0
    for release in plan:
        line = f"{release['tag_name']} ({release['size'] / 1e6:.0f} MB)"
        if args.dry_run:
            print("would delete " + line)
            continue
        try:
            _gh("api", "-X", "DELETE", f"repos/{args.repo}/releases/{release['id']}")
            print("deleted " + line, flush=True)
        except subprocess.CalledProcessError as e:
            answer = (e.stderr or "").strip()
            if "HTTP 404" in answer:
                # Deleted by hand, or by a prune running beside this one.
                print("already gone " + line)
            elif "rate limit" in answer.lower():
                print(f"::warning::GitHub's rate limit is reached at {line}: "
                      "the next run goes on from here")
                break
            else:
                failures += 1
                print(f"::warning::could not delete {line}: {answer}")
        time.sleep(args.pause)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""What scripts/prune_releases.py deletes: the releases of old versions -
never one of the newest five, never one of the newest two x.y.0, never the
newest with macOS archives, never a release that is not a version, a draft or
a pre-release. Run with

    python3 -m unittest discover -s scripts/tests -v

which .github/workflows/source-checks.yml does on every change under
scripts/tests.
"""
import importlib.util
import json
import os
import subprocess
import sys
import tempfile
import unittest
import unittest.mock
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent / "prune_releases.py"
spec = importlib.util.spec_from_file_location("prune_releases", SCRIPT)
prune = importlib.util.module_from_spec(spec)
sys.modules["prune_releases"] = prune
spec.loader.exec_module(prune)


def release(tag, draft=False, prerelease=False, id=None, macos=False):
    systems = ["Linux", "Windows"] + ["MacOS"] * macos
    return {"id": id or abs(hash(tag)) % 10**9, "tag_name": tag, "draft": draft,
            "prerelease": prerelease, "size": 1000,
            "assets": [f"UltraCanvas-SDK-{system}-{tag[1:]}-arm64.tar.gz" for system in systems]}


def deleted(tags, **kwargs):
    releases = [t if isinstance(t, dict) else release(t) for t in tags]
    return [r["tag_name"] for r in prune.plan_deletions(releases, **kwargs)]


class Plan(unittest.TestCase):
    def test_the_newest_five_stay(self):
        self.assertEqual(deleted([f"v0.9.{n}" for n in range(700, 708)]),
                         ["v0.9.700", "v0.9.701", "v0.9.702"])

    def test_five_or_fewer_all_stay(self):
        self.assertEqual(deleted([f"v0.9.{n}" for n in range(1, 6)]), [])
        self.assertEqual(deleted([]), [])

    def test_versions_are_numbers_not_text(self):
        # As text, 0.9.99 is newer than 0.9.782 and 0.9.x newer than 0.10.x.
        self.assertEqual(deleted(["v0.9.99", "v0.9.100", "v0.9.782", "v0.10.1", "v0.10.2", "v0.10.3"]),
                         ["v0.9.99"])

    def test_the_listing_order_does_not_matter(self):
        # A repeated build publishes 0.9.781 after 0.9.782.
        self.assertEqual(deleted(["v0.9.781", "v0.9.782", "v0.9.704", "v0.9.706", "v0.9.703", "v0.9.705"]),
                         ["v0.9.703"])

    def test_the_first_of_a_series_is_counted_on_its_own(self):
        tags = ["v0.8.0", "v0.9.0", "v0.10.0"] + [f"v0.10.{n}" for n in range(1, 8)]
        self.assertEqual(deleted(tags), ["v0.8.0", "v0.10.1", "v0.10.2"])

    def test_the_newest_with_macos_archives_stays(self):
        # macOS is built for the newest version alone (build.yml, release-macos):
        # on a busy day the newest five can all be without.
        def tags(*macos):
            return [release(f"v0.9.{n}", macos=n in macos) for n in range(1, 10)]
        self.assertEqual(deleted(tags(1, 2, 3)), ["v0.9.1", "v0.9.2", "v0.9.4"])
        # One of the five has them: no other is kept for it.
        self.assertEqual(deleted(tags(2, 3, 6)), ["v0.9.1", "v0.9.2", "v0.9.3", "v0.9.4"])
        # A draft's do not count, nor do those of what is not a version.
        self.assertEqual(deleted([release("v0.9.8", draft=True, macos=True), release("v1-models", macos=True),
                                  *tags(2)[:7]]), ["v0.9.1"])

    def test_a_release_that_is_not_a_version_stays(self):
        tags = ["translation-models-r1", "whisper-server-v1.9.0-r1", "v1.0", "v0.9.1-rc1", "0.9.1", "xv0.9.1"]
        self.assertEqual(deleted(tags, keep_minor=1, keep_major=1), [])

    def test_drafts_and_pre_releases_stay_and_are_not_counted(self):
        tags = [release("v0.9.9", draft=True), release("v0.9.8", prerelease=True),
                "v0.9.7", "v0.9.6", release("v0.9.1", draft=True)]
        self.assertEqual(deleted(tags, keep_minor=1), ["v0.9.6"])

    def test_a_short_listing_deletes_only_what_the_full_one_would(self):
        tags = [f"v0.9.{n}" for n in range(1, 40)]
        full = set(deleted(tags))
        for part in (tags[:10], tags[10:], tags[::3]):
            self.assertLessEqual(set(deleted(part)), full)


# Answers the listing from $RELEASES, writes each deletion to $DELETED, and
# fails the release ids named in the variables.
GH = """#!/bin/sh
case "$*" in
  *DELETE*) id="${4##*/}"
            [ "$id" = "$GONE" ] && { echo "gh: Not Found (HTTP 404)" >&2; exit 1; }
            [ "$id" = "$REFUSED" ] && { echo "gh: Forbidden (HTTP 403)" >&2; exit 1; }
            [ "$id" = "$LIMITED" ] && { echo "gh: You have exceeded a secondary rate limit (HTTP 403)" >&2; exit 1; }
            echo "$4" >> "$DELETED" ;;
  *) cat "$RELEASES" ;;
esac
"""


@unittest.skipIf(os.name == "nt", "the stand-in gh is a shell script")
class Run(unittest.TestCase):
    def run_script(self, *args, **env):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            (folder / "gh").write_text(GH)
            (folder / "gh").chmod(0o755)
            listed = [release(f"v0.9.{n}", id=n) for n in range(1, 9)] + [release("translation-models-r1", id=99)]
            (folder / "releases").write_text("\n".join(json.dumps(r) for r in listed))
            done = subprocess.run(
                [sys.executable, str(SCRIPT), "--repo", "o/r", "--pause", "0", *args],
                capture_output=True, text=True,
                env={**os.environ, "PATH": f"{folder}{os.pathsep}{os.environ['PATH']}",
                     "RELEASES": str(folder / "releases"), "DELETED": str(folder / "deleted"),
                     "GONE": "", "REFUSED": "", "LIMITED": "", **env})
            gone = folder / "deleted"
            return done, gone.read_text().split() if gone.exists() else []

    def test_it_deletes_the_releases_by_id(self):
        done, gone = self.run_script()
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual(gone, [f"repos/o/r/releases/{n}" for n in (1, 2, 3)])
        self.assertIn("staying: v0.9.4, v0.9.5, v0.9.6, v0.9.7, v0.9.8, translation-models-r1", done.stdout)

    def test_it_asks_for_the_names_of_the_files(self):
        # plan_deletions goes by them, and would keep nothing without.
        with unittest.mock.patch.object(prune, "_gh") as gh:
            gh.return_value = ""
            self.assertEqual(prune._list_releases("o/r"), [])
        self.assertIn("assets: [.assets[].name]", gh.call_args.args[-1])

    def test_a_dry_run_deletes_nothing(self):
        done, gone = self.run_script("--dry-run")
        self.assertEqual((done.returncode, gone), (0, []))
        self.assertEqual(done.stdout.count("would delete"), 3)

    def test_one_already_gone_is_no_failure(self):
        done, gone = self.run_script(GONE="1")
        self.assertEqual((done.returncode, len(gone)), (0, 2))

    def test_a_refusal_is_reported_and_the_others_go_on(self):
        done, gone = self.run_script(REFUSED="1")
        self.assertEqual((done.returncode, len(gone)), (1, 2))
        self.assertIn("::warning::could not delete v0.9.1", done.stdout)

    def test_the_rate_limit_ends_the_run_without_failing_it(self):
        done, gone = self.run_script(LIMITED="2")
        self.assertEqual((done.returncode, gone), (0, ["repos/o/r/releases/1"]))

    def test_keeping_none_is_refused(self):
        done, gone = self.run_script("--minor", "0")
        self.assertNotEqual(done.returncode, 0)
        self.assertEqual(gone, [])


if __name__ == "__main__":
    unittest.main()

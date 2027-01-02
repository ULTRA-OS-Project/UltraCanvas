#!/usr/bin/env python3
"""The steps that turn a version into a GitHub release.

"Tag the version" of changelog-fold.yml: the tag is made with the version's
commit, while that commit is main's. GitHub refused the ones the release
build made hours later, once no branch had the commit's workflow files any
more (0.9.730, 0.9.734, 0.9.735 and 0.9.764, 2026-12). The step runs in a
clone of a repository made here.

"Create the release ..." of build.yml: it uses that tag, and marks the newest
version as GitHub's "Latest", not the one made last. A release build repeated
because GitHub had no machine for its macOS job
(scripts/rerun_dropped_builds.py) can end after a newer one's.

The scripts are taken from the workflow files; `gh` is a stand-in. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import yaml

WORKFLOWS = Path(__file__).resolve().parent.parent.parent / ".github" / "workflows"

# $RELEASES are the tags that have a release, $TAGS those that have none. What
# would change something is written to $LOG.
FAKE_GH = """#!/usr/bin/env bash
has() { case " $1 " in *" $2 "*) ;; *) return 1 ;; esac; }
missing() { echo '{"message":"Not Found","status":"404"}'; echo "gh: Not Found (HTTP 404)" >&2; exit 1; }
case "$1 $2" in
    "api "*"/releases?"*)       [ -z "$RELEASES" ] || printf '%s\\n' $RELEASES ;;
    "api "*"/releases/tags/"*)  [ -z "$GH_DOWN" ] || { echo "gh: Bad Gateway (HTTP 502)" >&2; exit 1; }
                                has "$RELEASES" "${2##*/}" || missing; echo "https://github.com/${2##*/}" ;;
    "api "*"/git/ref/tags/"*)   has "$RELEASES $TAGS" "${2##*/}" || missing ;;
    "release view")             has "$RELEASES" "$3" || exit 1 ;;
    "release create"|"release upload") echo "$*" >> "$LOG" ;;
    *) echo "unexpected: gh $*" >&2; exit 64 ;;
esac
"""


def script(workflow, job, name):
    steps = yaml.safe_load((WORKFLOWS / workflow).read_text())["jobs"][job]["steps"]
    return next(s["run"] for s in steps if s.get("name") == name)


class Steps(unittest.TestCase):
    def setUp(self):
        self.dir = Path(tempfile.mkdtemp(prefix="release-steps-test-"))
        self.addCleanup(shutil.rmtree, self.dir, ignore_errors=True)
        (self.dir / "bin").mkdir()
        gh = self.dir / "bin" / "gh"
        gh.write_text(FAKE_GH)
        gh.chmod(0o755)
        self.log = self.dir / "log"
        self.log.touch()

    def run_step(self, text, cwd, releases=(), tags=(), **env):
        """Runs a step as GitHub runs one that names no shell."""
        self.assertNotIn("${{", text)
        env = dict(os.environ, PATH=f"{self.dir / 'bin'}{os.pathsep}{os.environ['PATH']}",
                   RELEASES=" ".join(releases), TAGS=" ".join(tags), LOG=str(self.log), **env)
        done = subprocess.run(["bash", "-e", "-c", text], cwd=cwd, env=env, capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        return done.stdout


@unittest.skipUnless(shutil.which("bash") and shutil.which("git"), "needs bash and git")
class TagTheVersion(Steps):
    def setUp(self):
        super().setUp()
        self.origin, self.work = self.dir / "origin.git", self.dir / "work"
        subprocess.run(["git", "init", "-q", "--bare", "-b", "main", self.origin], check=True)
        subprocess.run(["git", "clone", "-q", self.origin, self.work], check=True, capture_output=True)

    def git(self, *args, cwd=None):
        return subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.com",
                               "-c", "commit.gpgsign=false", *args], cwd=cwd or self.work, check=True,
                              capture_output=True, text=True).stdout.strip()

    def commit(self, first_line):
        """Pushes a fold commit whose changelog starts with this line."""
        log = self.work / "Docs" / "UltraCanvas" / "CHANGELOG.md"
        log.parent.mkdir(parents=True, exist_ok=True)
        log.write_text(first_line + "\n- Something.\n")
        self.git("add", "-A")
        self.git("commit", "-q", "--allow-empty", "-m", "Changelog")
        self.git("push", "-q", "origin", "HEAD:main")
        return self.git("rev-parse", "HEAD")

    def tag(self, sha, **more):
        return self.run_step(script("changelog-fold.yml", "fold", "Tag the version"), self.work,
                             REPO="owner/repo", SHA=sha, **more)

    def tags(self):
        """The tags of the repository on GitHub's side: {name: commit}."""
        lines = self.git("for-each-ref", "--format=%(refname:short) %(objectname)", "refs/tags",
                         cwd=self.origin).splitlines()
        return dict(line.split() for line in lines)

    def test_the_versions_commit_is_tagged(self):
        sha = self.commit("#### 2026-12-26 *0.9.769*")
        self.commit("#### 2026-12-26 *0.9.770*")        # main has moved on
        self.tag(sha)
        self.assertEqual(self.tags(), {"v0.9.769": sha})

    def test_a_fold_of_applications_alone_takes_the_tag_along(self):
        self.tag(self.commit("#### 2026-12-26 *0.9.769*"))
        newer = self.commit("#### 2026-12-26 *0.9.769*")
        self.tag(newer)
        self.assertEqual(self.tags(), {"v0.9.769": newer})

    def test_the_tag_of_a_release_never_moves(self):
        first = self.commit("#### 2026-12-26 *0.9.769*")
        self.tag(first)
        self.assertIn("released already", self.tag(self.commit("#### 2026-12-26 *0.9.769*"),
                                                   releases=["v0.9.769"]))
        self.assertEqual(self.tags(), {"v0.9.769": first})

    def test_nor_when_github_does_not_answer(self):
        first = self.commit("#### 2026-12-26 *0.9.769*")
        self.tag(first)
        self.assertIn("::warning::", self.tag(self.commit("#### 2026-12-26 *0.9.769*"), GH_DOWN="1"))
        self.assertEqual(self.tags(), {"v0.9.769": first})

    def test_no_version_no_tag(self):
        self.assertIn("::warning::", self.tag(self.commit("# Changelog")))
        self.assertEqual(self.tags(), {})

    def test_it_comes_before_the_release_build_and_never_stops_it(self):
        steps = yaml.safe_load((WORKFLOWS / "changelog-fold.yml").read_text())["jobs"]["fold"]["steps"]
        names = [s.get("name") for s in steps]
        self.assertEqual([names.index(n) - names.index("Commit and push")
                          for n in ("Tag the version", "Start the release build")], [1, 2])
        self.assertIs(steps[names.index("Tag the version")]["continue-on-error"], True)


@unittest.skipUnless(shutil.which("bash") and shutil.which("jq"), "needs bash and jq")
class CreateTheRelease(Steps):
    STEP = "Create the release and attach the SDKs, UltraCanvasStart and the installers"

    def publish(self, version, *releases, tags=(), rows='["ubuntu-22.04"]', installers=()):
        """The `gh release create` and `upload` calls the step makes."""
        (self.dir / "sdk-release").mkdir()
        (self.dir / "sdk-release" / f"UltraCanvas-SDK-Linux-{version}-x86_64.tar.xz").touch()
        for arch in installers:
            (self.dir / "sdk-release" / f"UltraCanvas-Setup-Windows-{version}-{arch}.exe").touch()
        text = script("build.yml", "publish-sdk", self.STEP)
        self.output = self.run_step(text.replace("${{ github.repository }}", "owner/repo"), self.dir, releases, tags,
                      VERSION=version, TARGET="abc", ROWS=rows, PICKED="false")
        return self.log.read_text().splitlines()

    def create(self, version, *releases, **more):
        call, upload = self.publish(version, *releases, **more)
        self.assertTrue(call.startswith(f"release create v{version} "), call)
        self.assertTrue(upload.startswith(f"release upload v{version} "), upload)
        return call

    def test_it_uses_the_tag_the_fold_made(self):
        call = self.create("0.9.769", "v0.9.767", tags=["v0.9.768", "v0.9.769"])
        self.assertIn(" --verify-tag ", call)
        self.assertNotIn("--target", call)

    def test_without_a_tag_it_makes_one(self):
        call = self.create("0.9.769", "v0.9.767", tags=["v0.9.768"])
        self.assertIn(" --target abc ", call)
        self.assertNotIn("--verify-tag", call)

    def test_the_newest_version_is_the_latest(self):
        self.assertIn(" --latest=true ", self.create("0.9.754", "v0.9.753", "v0.9.99"))

    def test_and_by_number_not_by_letter(self):
        self.assertIn(" --latest=true ", self.create("0.10.0", "v0.9.754"))

    def test_an_older_one_made_later_is_not(self):
        self.assertIn(" --latest=false ", self.create("0.9.99", "v0.9.100"))

    def test_a_tag_without_a_release_does_not_count(self):
        self.assertIn(" --latest=true ", self.create("0.9.753", "v0.9.752", tags=["v0.9.753", "v0.9.754"]))

    def test_the_first_release(self):
        self.assertIn(" --latest=true ", self.create("0.9.754"))

    def test_other_releases_do_not_count(self):
        self.assertIn(" --latest=true ", self.create("0.9.754", "sysroot-2026-12", "whisper-server-v1.9.0-r1"))

    def test_a_release_that_exists_keeps_its_mark_and_its_tag(self):
        calls = self.publish("0.9.753", "v0.9.753", "v0.9.754")
        self.assertEqual([c.split()[:2] for c in calls], [["release", "upload"]])

    def test_the_windows_installers_are_attached(self):
        upload = self.publish("0.9.820", rows='["ubuntu-22.04", "windows-latest", "windows-11-arm"]',
                              installers=["x86_64", "arm64"])[-1]
        for arch in ("x86_64", "arm64"):
            self.assertIn(f" sdk-release/UltraCanvas-Setup-Windows-0.9.820-{arch}.exe ", upload)
        self.assertNotIn("Windows installers instead of", self.output)

    def test_a_missing_installer_is_said(self):
        self.publish("0.9.820", rows='["windows-latest", "windows-11-arm"]', installers=["x86_64"])
        self.assertIn("::warning::1 Windows installers instead of 2", self.output)

    def test_a_release_without_windows_expects_none(self):
        self.publish("0.9.820", rows='["macos-15"]')
        self.assertNotIn("Windows installers instead of", self.output)

    def test_the_installers_are_downloaded_when_a_windows_row_built(self):
        steps = yaml.safe_load((WORKFLOWS / "build.yml").read_text())["jobs"]["publish-sdk"]["steps"]
        names = [s.get("name") for s in steps]
        download = steps[names.index("Download the Windows installers")]
        self.assertLess(names.index("Download the Windows installers"), names.index(self.STEP))
        self.assertEqual(download["if"], "contains(needs.gate.outputs.os, 'windows')")
        self.assertEqual(download["with"]["pattern"], "UltraCanvas-Setup-Windows-*")
        self.assertEqual(download["with"]["path"], "sdk-release")


if __name__ == "__main__":
    unittest.main()

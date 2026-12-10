#!/usr/bin/env python3
"""What .claude/hooks/check-delivery.sh calls unpushed, on real git
repositories made here: an origin, a clone with a session branch, and main
moving on. A commit is unpushed when no remote ref holds it - and never when
the default branch has it, which the hook got wrong after a squash merge (the
branch deleted on GitHub, restarted from main in the clone, its stale copy
still naming the pre-merge commits) and when main gained commits before a
session restarted its branch from it. Needs git and jq; run with

    python3 -m unittest discover -s scripts/tests -v
"""
import json
import os
import shutil
import subprocess
import tempfile
import re
import unittest
from pathlib import Path
from unittest import mock

REPO = Path(__file__).resolve().parents[2]
HOOK = REPO / ".claude" / "hooks" / "check-delivery.sh"


def git(cwd, *args):
    return subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True,
                          text=True).stdout.strip()


@unittest.skipUnless(shutil.which("git") and shutil.which("jq") and shutil.which("bash"),
                     "needs git, jq and bash")
class CheckDeliveryTest(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        root = Path(self._tmp.name)
        self.env = dict(os.environ, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@example.com",
                        GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@example.com",
                        GIT_CONFIG_GLOBAL=str(root / "gitconfig"), GIT_CONFIG_NOSYSTEM="1")
        # Every git here, the hook's too, as a stranger with no config.
        self._env_patch = mock.patch.dict(os.environ, self.env)
        self._env_patch.start()
        self.origin = root / "origin.git"
        subprocess.run(["git", "init", "-q", "--bare", "-b", "main", str(self.origin)], check=True)
        seed = root / "seed"
        subprocess.run(["git", "init", "-q", "-b", "main", str(seed)], check=True)
        self.commit(seed, "base")
        git(seed, "remote", "add", "origin", str(self.origin))
        git(seed, "push", "-q", "origin", "main")
        self.seed = seed
        self.clone = root / "clone"
        subprocess.run(["git", "clone", "-q", str(self.origin), str(self.clone)], check=True)

    def tearDown(self):
        self._env_patch.stop()
        self._tmp.cleanup()

    def commit(self, cwd, name):
        file_name = re.sub(r"[^a-z0-9]+", "-", name.lower()) + ".txt"
        (Path(cwd) / file_name).write_text(name + "\n")
        git(cwd, "add", file_name)
        git(cwd, "commit", "-q", "-m", name)
        return git(cwd, "rev-parse", "--short", "HEAD")

    def main_gains(self, name):
        """A commit on origin's main, made elsewhere (a merge, the changelog fold)."""
        git(self.seed, "pull", "-q", "--ff-only", "origin", "main")
        sha = self.commit(self.seed, name)
        git(self.seed, "push", "-q", "origin", "main")
        return sha

    def run_hook(self, *args):
        result = subprocess.run(["bash", str(HOOK), *args], input="{}", capture_output=True,
                                text=True, env=dict(self.env, CLAUDE_PROJECT_DIR=str(self.clone)),
                                timeout=60)
        self.assertEqual(result.returncode, 0, result.stderr)
        return result.stdout

    def unpushed(self, *args):
        """The commits the hook names as unpushed ('' when it names none)."""
        out = self.run_hook(*args)
        if not out.strip():
            return ""
        data = json.loads(out)
        text = data.get("reason") or data.get("hookSpecificOutput", {}).get("additionalContext", "")
        if "Committed but not pushed:" not in text:
            return ""
        return text.split("Committed but not pushed:", 1)[1]

    def test_a_commit_on_no_remote_ref_is_unpushed(self):
        git(self.clone, "checkout", "-q", "-b", "claude/work")
        sha = self.commit(self.clone, "work")
        self.assertIn(sha, self.unpushed())

    def test_a_pushed_branch_is_not(self):
        git(self.clone, "checkout", "-q", "-b", "claude/work")
        self.commit(self.clone, "work")
        git(self.clone, "push", "-q", "-u", "origin", "claude/work")
        self.assertEqual(self.unpushed(), "")

    def test_main_s_squash_merge_on_a_restarted_branch_is_not(self):
        # The branch is pushed, squash-merged and deleted on origin; the clone
        # keeps the branch's stale copy, and restarts the branch from main.
        git(self.clone, "checkout", "-q", "-b", "claude/work")
        self.commit(self.clone, "work")
        git(self.clone, "push", "-q", "-u", "origin", "claude/work")
        merged = self.main_gains("squash-merge of claude/work")
        git(self.origin, "branch", "-D", "claude/work")
        git(self.clone, "fetch", "-q", "origin", "main")
        git(self.clone, "checkout", "-q", "-B", "claude/work", "origin/main")
        self.assertEqual(self.unpushed(), "", "main's merge commit was called unpushed")
        # ... and main moving on before the next session starts changes nothing.
        later = self.main_gains("changelog fold")
        git(self.clone, "fetch", "-q", "origin", "main")
        git(self.clone, "reset", "-q", "--hard", "origin/main")
        self.assertEqual(self.unpushed(), "")
        self.assertEqual(self.unpushed("--brief"), "")
        # A new commit on top is still unpushed, and only it.
        new = self.commit(self.clone, "follow-up")
        listed = self.unpushed()
        self.assertIn(new, listed)
        self.assertNotIn(merged, listed)
        self.assertNotIn(later, listed)

    def test_the_session_start_form_fetches_main_before_it_lists(self):
        # The branch was restarted from a main newer than the clone's copy of
        # origin/main: the brief must fetch main first, or main's commits read
        # as this checkout's.
        git(self.clone, "checkout", "-q", "-b", "claude/work")
        self.commit(self.clone, "work")
        git(self.clone, "push", "-q", "-u", "origin", "claude/work")
        newer = self.main_gains("newer main")
        git(self.clone, "fetch", "-q", "origin", "main:refs/remotes/origin/newer")
        git(self.clone, "reset", "-q", "--hard", "refs/remotes/origin/newer")
        git(self.clone, "update-ref", "-d", "refs/remotes/origin/newer")
        self.assertNotIn(newer, self.unpushed("--brief"))


if __name__ == "__main__":
    unittest.main()

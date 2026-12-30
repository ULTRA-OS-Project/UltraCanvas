#!/usr/bin/env python3
"""scripts/check_merge_drops.py: a merge that takes the side which moved a
block of CMakeLists.txt into a file of its own loses the lines the other side
added to the block meanwhile (#1504 nearly lost ULTRACANVAS_HAS_NATIVE_USER_FONTS
that way). Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import importlib.util
import io
import os
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent / "check_merge_drops.py"
spec = importlib.util.spec_from_file_location("check_merge_drops", SCRIPT)
drops = importlib.util.module_from_spec(spec)
sys.modules["check_merge_drops"] = drops
spec.loader.exec_module(drops)

BLOCK = """\
# Which platforms watch folders.
if(WIN32 OR APPLE)
    set(ULTRACANVAS_HAS_WATCH ON)
endif()
"""
ADDED = """\
# And install fonts for the user.
if(NOT IOS AND (WIN32 OR APPLE))
    set(ULTRACANVAS_HAS_USER_FONTS ON)
endif()
"""
TOP = "cmake_minimum_required(VERSION 3.20)\nproject(Demo VERSION 1.0)\n{block}add_subdirectory(lib)\n"


class Lines(unittest.TestCase):
    def test_comments_whitespace_and_closing_lines(self):
        self.assertEqual(drops.normalise("    set( X   ON )  # a comment"), "set( X ON )")
        self.assertIsNone(drops.normalise("# only a comment"))
        self.assertIsNone(drops.normalise("   "))
        self.assertIsNone(drops.normalise("endif()"))
        self.assertIsNone(drops.normalise("  )"))
        self.assertEqual(drops.normalise('message("a # b")'), 'message("a # b")')

    def test_statement_keys(self):
        self.assertEqual(drops.key_of("set(VERSION 1.2)"), "set(VERSION")
        self.assertEqual(drops.key_of("option(BUILD_X \"x\" ON)"), "option(BUILD_X")
        self.assertIsNone(drops.key_of("if(WIN32)"))

    def test_a_moved_line_still_counts(self):
        base = drops.Tree({"CMakeLists.txt": BLOCK})
        moved = drops.Tree({"CMakeLists.txt": "include(features.cmake)\n", "cmake/features.cmake": BLOCK})
        self.assertEqual(drops.missing(base, moved, base, moved), [])

    def test_a_line_both_sides_added_counts_once(self):
        base = drops.Tree({"CMakeLists.txt": "project(A)\n"})
        both = drops.Tree({"CMakeLists.txt": "project(A)\nset(X ON)\n"})
        self.assertEqual(drops.missing(base, both, both, both), [])


def run(cwd, *args, check=True):
    r = subprocess.run(["git", *args], cwd=cwd, capture_output=True, text=True)
    if check and r.returncode != 0:
        raise AssertionError(f"git {' '.join(args)}: {r.stderr}")
    return r


class Merges(unittest.TestCase):
    """main adds a line to the block a branch moves into cmake/features.cmake."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.repo = Path(self.tmp.name)
        run(self.repo, "init", "-q", "-b", "main")
        run(self.repo, "config", "user.email", "test@example.invalid")
        run(self.repo, "config", "user.name", "Test")
        run(self.repo, "config", "commit.gpgsign", "false")
        self.write("CMakeLists.txt", TOP.format(block=BLOCK))
        self.commit("base")
        run(self.repo, "checkout", "-q", "-b", "branch")
        self.write("CMakeLists.txt", TOP.format(block="include(cmake/features.cmake)\n"))
        self.write("cmake/features.cmake", BLOCK)
        self.commit("move the block")
        run(self.repo, "checkout", "-q", "main")
        self.write("CMakeLists.txt", TOP.format(block=BLOCK + ADDED))
        self.commit("main adds user fonts")
        run(self.repo, "checkout", "-q", "branch")
        self.old = os.getcwd()
        os.chdir(self.repo)

    def tearDown(self):
        os.chdir(self.old)
        self.tmp.cleanup()

    def write(self, path, text):
        p = self.repo / path
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text)

    def commit(self, message):
        run(self.repo, "add", "-A")
        run(self.repo, "commit", "-q", "-m", message)

    def merge_taking_the_move(self, module=BLOCK, message="Merge main"):
        run(self.repo, "merge", "--no-commit", "main", check=False)
        self.write("CMakeLists.txt", TOP.format(block="include(cmake/features.cmake)\n"))
        self.write("cmake/features.cmake", module)
        run(self.repo, "add", "-A")

    def check(self, *args):
        out = io.StringIO()
        with redirect_stdout(out):
            code = drops.main(list(args))
        return code, out.getvalue()

    def test_the_move_taken_loses_mains_line(self):
        self.merge_taking_the_move()
        code, out = self.check("--staged")
        self.assertEqual(code, 1)
        self.assertIn("CMakeLists.txt: set(ULTRACANVAS_HAS_USER_FONTS ON)", out)
        self.assertIn("if(NOT IOS AND (WIN32 OR APPLE))", out)
        run(self.repo, "commit", "-q", "-m", "Merge main")
        code, out = self.check("--base", "main")
        self.assertEqual(code, 1)
        self.assertIn("set(ULTRACANVAS_HAS_USER_FONTS ON)", out)

    def test_the_line_carried_into_the_moved_block(self):
        self.merge_taking_the_move(module=BLOCK + ADDED.replace("    ", "  "))   # re-indented: the same line
        self.assertEqual(self.check("--staged")[0], 0)
        run(self.repo, "commit", "-q", "-m", "Merge main")
        code, out = self.check("--base", "main")
        self.assertEqual(code, 0, out)
        self.assertIn("clean (1 merge commit(s)", out)

    def test_dropped_on_purpose(self):
        self.merge_taking_the_move()
        run(self.repo, "commit", "-q", "-m",
            "Merge main\n\nDropped on purpose: if(NOT IOS AND (WIN32 OR APPLE))\n"
            "Dropped on purpose:   set(ULTRACANVAS_HAS_USER_FONTS  ON) - fonts are gone here\n")
        self.assertEqual(self.check("--base", "main")[0], 0)

    def test_a_still_conflicted_build_file(self):
        run(self.repo, "merge", "--no-commit", "main", check=False)
        self.assertEqual(self.check("--staged")[0], 2)
        run(self.repo, "merge", "--abort")


class Edits(unittest.TestCase):
    """Both sides raise one value: the merge keeps one, and that is a choice."""

    def test_one_value_chosen(self):
        base = drops.Tree({"CMakeLists.txt": "project(A)\nset(VERSION 1.0)\n"})
        ours = drops.Tree({"CMakeLists.txt": "project(A)\nset(VERSION 1.2)\n"})
        theirs = drops.Tree({"CMakeLists.txt": "project(A)\nset(VERSION 1.1)\n"})
        self.assertEqual(drops.missing(base, ours, theirs, ours), [])

    def test_one_sides_new_statement_is_not_excused_by_its_own_other_lines(self):
        base = drops.Tree({"CMakeLists.txt": "project(A)\n"})
        theirs = drops.Tree({"CMakeLists.txt": "project(A)\nset(X ON)\n"})
        self.assertEqual(drops.missing(base, base, theirs, base, theirs_name="main"),
                         [("CMakeLists.txt", "set(X ON)", "main")])


if __name__ == "__main__":
    unittest.main()

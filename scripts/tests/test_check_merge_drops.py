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
        # The first word is a sub-command there: the second one names the thing.
        self.assertEqual(drops.key_of("list(APPEND SOURCES a.cpp)"), "list(APPEND SOURCES")
        self.assertEqual(drops.key_of("add_test(NAME ATest COMMAND ATest)"), "add_test(NAME ATest")
        self.assertEqual(drops.key_of("list(APPEND"), "list(APPEND")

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


class OneLineTwoEdits(unittest.TestCase):
    """Both sides change the same line that is no statement of its own - a line
    of a list both add a name to. The right merge has a third line with both
    edits, and neither side's (#1726, whose merge kept QRreader and
    UltraCloudAdmin and was told it had dropped two lines)."""

    BASE = "        FontFinder UltraCharMap UltraNewsAdmin UltraFeedback"
    OURS = "        FontFinder UltraCharMap UltraNewsAdmin UltraCloudAdmin UltraFeedback"
    THEIRS = "        FontFinder UltraCharMap QRreader UltraNewsAdmin UltraFeedback"
    BOTH = "        FontFinder UltraCharMap QRreader UltraNewsAdmin UltraCloudAdmin UltraFeedback"

    def missing(self, base, ours, theirs, merged):
        trees = [drops.Tree({"CMakeLists.txt": f"foreach(app\n{text}\n        Texter)\n"})
                 for text in (base, ours, theirs, merged)]
        return [(text, side) for _, text, side in drops.missing(*trees, theirs_name="main")]

    def test_both_names_kept(self):
        self.assertEqual(self.missing(self.BASE, self.OURS, self.THEIRS, self.BOTH), [])

    def test_one_sides_line_taken_loses_the_others_name(self):
        self.assertEqual(self.missing(self.BASE, self.OURS, self.THEIRS, self.OURS),
                         [(self.THEIRS.strip(), "main")])
        self.assertEqual(self.missing(self.BASE, self.OURS, self.THEIRS, self.THEIRS),
                         [(self.OURS.strip(), "this branch")])

    def test_neither_edit_kept(self):
        self.assertEqual(self.missing(self.BASE, self.OURS, self.THEIRS, self.BASE),
                         [(self.THEIRS.strip(), "main"), (self.OURS.strip(), "this branch")])

    def test_a_third_name_lost_on_the_way(self):
        lost = self.BOTH.replace("FontFinder ", "")
        self.assertEqual(len(self.missing(self.BASE, self.OURS, self.THEIRS, lost)), 2)

    def test_one_side_adds_a_name_the_other_takes_one_out(self):
        theirs = self.BASE.replace("FontFinder ", "")
        self.assertEqual(self.missing(self.BASE, self.OURS, theirs, self.OURS.replace("FontFinder ", "")), [])
        # The name taken out is back: the edit is lost as much as an added name.
        self.assertEqual(self.missing(self.BASE, self.OURS, theirs, self.OURS), [(theirs.strip(), "main")])

    def test_one_sides_line_has_the_others_edit_already(self):
        self.assertEqual(self.missing(self.BASE, self.OURS, self.BOTH, self.BOTH), [])

    def test_a_condition_both_sides_widened(self):
        base, ours, theirs = "if(WIN32 OR APPLE)", "if(WIN32 OR APPLE OR ANDROID)", "if(NOT IOS AND (WIN32 OR APPLE))"
        self.assertEqual(self.missing(base, ours, theirs, "if(NOT IOS AND (WIN32 OR APPLE OR ANDROID))"), [])
        self.assertEqual(self.missing(base, ours, theirs, theirs), [(ours, "this branch")])

    def test_a_line_that_stands_twice_needs_both_merged(self):
        def twice(a, b):
            return drops.Tree({"CMakeLists.txt": f"{a}\n", "Tests/CMakeLists.txt": f"{b}\n"})
        trees = [twice(t, t) for t in (self.BASE, self.OURS, self.THEIRS)]
        self.assertEqual(drops.missing(*trees, twice(self.BOTH, self.BOTH)), [])
        found = drops.missing(*trees, twice(self.BOTH, self.OURS), theirs_name="main")
        self.assertEqual([(text, side) for _, text, side in found], [(self.THEIRS.strip(), "main")])

    def test_a_new_line_is_not_excused_by_a_longer_one(self):
        base, theirs = "FontFinder", "FontFinder\nQRreader"
        self.assertEqual(self.missing(base, "FontFinder UltraCloudAdmin", theirs, "FontFinder UltraCloudAdmin"),
                         [("QRreader", "main")])

    def test_both_sides_add_their_own_word_of_the_same_kind(self):
        base, ours, theirs = "if(WIN32 OR APPLE)", "if(WIN32 OR APPLE OR ANDROID)", "if(WIN32 OR APPLE OR IOS)"
        self.assertEqual(self.missing(base, ours, theirs, "if(WIN32 OR APPLE OR ANDROID OR IOS)"), [])
        self.assertEqual(len(self.missing(base, ours, theirs, "if(WIN32 OR APPLE OR ANDROID OR)")), 2)

    def test_words_inside_a_string(self):
        line = 'set(FLAGS "${FLAGS} -Wall%s")'
        base, ours, theirs = line % "", line % " -Wextra", line % " -Wshadow"
        self.assertEqual(self.missing(base, ours, theirs, line % " -Wextra -Wshadow"), [])
        self.assertEqual(self.missing(base, ours, theirs, ours), [(theirs, "main")])


class AddedBeside(unittest.TestCase):
    """Both sides add a statement of the same kind. Where each adds something
    of its own - to a list, a target, the tests - neither is the other's value
    and the merge needs both; until #1751 any other `list(APPEND ...)` of the
    merge excused a lost one."""

    def missing(self, base, ours, theirs, merged, name="CMakeLists.txt"):
        trees = [drops.Tree({name: f"project(A)\n{text}\n"} if isinstance(text, str) else text)
                 for text in (base, ours, theirs, merged)]
        return [(text, side) for _, text, side in drops.missing(*trees, theirs_name="main")]

    def test_a_statement_that_adds_is_lost(self):
        for ours, theirs in (
                ("list(APPEND SOURCES a.cpp)", "list(APPEND SOURCES b.cpp)"),
                ("list(APPEND SOURCES a.cpp)", "list(APPEND LIBRARIES z)"),
                ("add_test(NAME ATest COMMAND ATest)", "add_test(NAME BTest COMMAND BTest)"),
                ("target_link_libraries(App PRIVATE a)", "target_link_libraries(App PRIVATE b)"),
                ("target_sources(App PRIVATE a.cpp)", "target_sources(App PRIVATE b.cpp)"),
                ("add_dependencies(App a)", "add_dependencies(App b)"),
                ("install(TARGETS A)", "install(TARGETS B)"),
                ("set(SOURCES ${SOURCES} a.cpp)", "set(SOURCES ${SOURCES} b.cpp)"),
                ('set(FLAGS "${FLAGS} -a")', 'set(FLAGS "${FLAGS} -b")')):
            with self.subTest(ours=ours, theirs=theirs):
                self.assertEqual(self.missing("", ours, theirs, ours), [(theirs, "main")])
                self.assertEqual(self.missing("", ours, theirs, theirs), [(ours, "this branch")])
                self.assertEqual(self.missing("", ours, theirs, f"{ours}\n{theirs}"), [])

    def test_two_new_statements_written_as_one(self):
        ours, theirs = "list(APPEND SOURCES a.cpp)", "list(APPEND SOURCES b.cpp)"
        self.assertEqual(self.missing("", ours, theirs, "list(APPEND SOURCES a.cpp b.cpp)"), [])

    def test_a_list_both_sides_made_longer(self):
        for line in ("list(APPEND SOURCES a.cpp%s)", "set(SOURCES a.cpp%s)", "target_link_libraries(App PRIVATE a%s)"):
            base, ours, theirs = line % "", line % " b.cpp", line % " c.cpp"
            with self.subTest(line=line):
                self.assertEqual(self.missing(base, ours, theirs, ours), [(theirs, "main")])
                self.assertEqual(self.missing(base, ours, theirs, line % " b.cpp c.cpp"), [])

    def test_the_same_word_replaced_is_a_choice(self):
        for line in ("set(VERSION %s)", "project(Demo VERSION %s LANGUAGES CXX)", "list(APPEND SOURCES %s)",
                     "target_link_libraries(App %s a)", 'set(TEXT "%s")'):
            base, ours, theirs = line % "one", line % "two", line % "three"
            with self.subTest(line=line):
                self.assertEqual(self.missing(base, ours, theirs, ours), [])
                self.assertEqual(self.missing(base, ours, theirs, theirs), [])

    def test_a_new_name_both_sides_give_a_value(self):
        for line in ("set(LIMIT %s)", "option(LIMIT %s)", "find_package(ZLIB %s)", "add_library(Core %s)"):
            with self.subTest(line=line):
                self.assertEqual(self.missing("", line % "A", line % "B", line % "A"), [])

    def test_one_more_value_beside_the_one_that_was_there(self):
        # main gives the platform a value of its own and leaves the default alone.
        base, ours, theirs = "set(LIMIT 1)", "set(LIMIT 2)", "set(LIMIT 1)\nset(LIMIT 3)"
        self.assertEqual(self.missing(base, ours, theirs, ours), [("set(LIMIT 3)", "main")])

    def test_the_same_line_of_two_files(self):
        def files(a, b):
            return {"A/CMakeLists.txt": f"set(VERSION {a})\n", "B/CMakeLists.txt": f"set(VERSION {b})\n"}
        self.assertEqual(self.missing(files("1.0", "1.0"), files("1.1", "1.0"), files("1.0", "1.2"),
                                      files("1.1", "1.0")), [("set(VERSION 1.2)", "main")])
        self.assertEqual(self.missing(files("1.0", "1.0"), files("1.1", "1.0"), files("1.2", "1.0"),
                                      files("1.1", "1.0")), [])

    def test_a_choice_in_a_block_one_side_moved(self):
        moved = {"CMakeLists.txt": "include(cmake/x.cmake)\n", "cmake/x.cmake": "set(VERSION 1.1)\n"}
        self.assertEqual(self.missing({"CMakeLists.txt": "set(VERSION 1.0)\n"}, moved,
                                      {"CMakeLists.txt": "set(VERSION 1.2)\n"}, moved), [])


if __name__ == "__main__":
    unittest.main()

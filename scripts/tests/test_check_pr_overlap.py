#!/usr/bin/env python3
"""The parts of scripts/check_pr_overlap.py that need no repository: which
of another branch's files are among the paths asked about (--paths), which
pull requests of the REST list are branches of this repository, and which
conflicts scripts/merge_main.py resolves by rule. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import importlib.util
import sys
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent / "check_pr_overlap.py"
spec = importlib.util.spec_from_file_location("check_pr_overlap", SCRIPT)
check = importlib.util.module_from_spec(spec)
sys.modules["check_pr_overlap"] = check
spec.loader.exec_module(check)

THEIRS = {
    "VirtualFS/core/VirtualFSCompression.cpp",
    "VirtualFS/README.md",
    "VirtualFSExtras/notes.md",
    "Tests/Fuzz/IconReaderFuzz.cpp",
    "README.md",
}


class TouchedAmong(unittest.TestCase):
    def test_a_file(self):
        self.assertEqual(check.touched_among(["README.md"], THEIRS), ["README.md"])

    def test_a_file_nobody_changes(self):
        self.assertEqual(check.touched_among(["CMakeLists.txt"], THEIRS), [])

    def test_a_folder_takes_what_is_under_it(self):
        self.assertEqual(check.touched_among(["VirtualFS"], THEIRS),
                         ["VirtualFS/README.md", "VirtualFS/core/VirtualFSCompression.cpp"])

    def test_a_folder_is_not_a_prefix_of_a_name(self):
        # VirtualFSExtras/ is not under VirtualFS/, README.md.bak not README.md.
        self.assertNotIn("VirtualFSExtras/notes.md", check.touched_among(["VirtualFS/"], THEIRS))
        self.assertEqual(check.touched_among(["README"], THEIRS), [])

    def test_a_trailing_slash_is_the_same_folder(self):
        self.assertEqual(check.touched_among(["Tests/Fuzz/"], THEIRS),
                         ["Tests/Fuzz/IconReaderFuzz.cpp"])

    def test_the_whole_tree(self):
        self.assertEqual(check.touched_among(["."], THEIRS), sorted(THEIRS))

    def test_a_file_named_twice_is_listed_once(self):
        self.assertEqual(check.touched_among(["VirtualFS", "VirtualFS/README.md"], THEIRS).count(
            "VirtualFS/README.md"), 1)


class PrHeadsFromRest(unittest.TestCase):
    def test_branches_of_this_repository(self):
        items = [
            {"number": 12, "head": {"ref": "claude/a", "repo": {"full_name": "Owner/Repo"}}},
            {"number": 13, "head": {"ref": "claude/b", "repo": {"full_name": "owner/repo"}}},
        ]
        self.assertEqual(check.pr_heads_from_rest(items, "owner/repo"),
                         [("claude/a", 12), ("claude/b", 13)])

    def test_a_fork_is_left_out(self):
        # Its head branch is not on this remote; a same-named branch here is another branch.
        items = [{"number": 14, "head": {"ref": "main", "repo": {"full_name": "someone/repo"}}}]
        self.assertEqual(check.pr_heads_from_rest(items, "owner/repo"), [])

    def test_a_deleted_fork(self):
        items = [{"number": 15, "head": {"ref": "gone", "repo": None}}]
        self.assertEqual(check.pr_heads_from_rest(items, "owner/repo"), [])


HISTORY = """// Thing.h
{new}// Version: 1.4.0 - the first thing
// Last Modified: 2026-12-01
#pragma once
int First();
int Last();
"""


class MigrationsOnBoth(unittest.TestCase):
    """Which Django applications get migrations from both branches."""

    def test_two_after_the_same_one(self):
        self.assertEqual(check.migrations_on_both({"P/shops/migrations": {"0003_a"}, "P/store/migrations": {"0010_a"}},
                                                  {"P/shops/migrations": {"0003_b", "0004_b"}, "P/promote/migrations": {"0006_b"}}),
                         ["P/shops/migrations"])

    def test_a_branch_built_on_the_other_brings_no_second_one(self):
        self.assertEqual(check.migrations_on_both({"P/shops/migrations": {"0003_a", "0004_c"}}, {"P/shops/migrations": {"0003_a"}}), [])


class ResolvedByRule(unittest.TestCase):
    """Which conflicts scripts/merge_main.py resolves by itself."""

    def test_two_entries_on_top_of_one_header_history(self):
        base = HISTORY.format(new="")
        ours = HISTORY.format(new="// Version: 1.5.0 - ours\n")
        theirs = HISTORY.format(new="// Version: 1.5.0 - theirs\n")
        self.assertTrue(check.resolved_by_rule("include/Thing.h", base, ours, theirs))

    def test_the_same_lines_of_code_changed_too(self):
        base = HISTORY.format(new="")
        ours = HISTORY.format(new="// Version: 1.5.0 - ours\n").replace("int Last", "long Last")
        theirs = HISTORY.format(new="// Version: 1.5.0 - theirs\n").replace("int Last", "short Last")
        self.assertFalse(check.resolved_by_rule("include/Thing.h", base, ours, theirs))

    def test_a_translated_catalogue_with_keys_side_by_side(self):
        base = '{"Apple": "Apfel", "Egg": "Ei"}'
        ours = '{"Apple": "Apfel", "Cheese": "Kaese", "Egg": "Ei"}'
        theirs = '{"Apple": "Apfel", "Bread": "Brot", "Egg": "Ei"}'
        self.assertTrue(check.resolved_by_rule("media/locale/de/App.json", base, ours, theirs))
        self.assertTrue(check.resolved_by_rule("media/locale/de/base/Text.json", base, ours, theirs))

    def test_one_translation_changed_two_ways(self):
        self.assertFalse(check.resolved_by_rule("media/locale/de/App.json", '{"Apple": "Apfel"}',
                                                '{"Apple": "Der Apfel"}', '{"Apple": "Ein Apfel"}'))

    def test_the_hand_curated_english_base_sets_stay_real(self):
        base = '{"Apple": "Apple", "Egg": "Egg"}'
        ours = '{"Apple": "Apple", "Cheese": "Cheese", "Egg": "Egg"}'
        theirs = '{"Apple": "Apple", "Bread": "Bread", "Egg": "Egg"}'
        self.assertFalse(check.resolved_by_rule("media/locale/en/base/Text.json", base, ours, theirs))

    def test_a_file_one_side_deleted(self):
        self.assertFalse(check.resolved_by_rule("include/Thing.h", HISTORY.format(new=""), None,
                                                HISTORY.format(new="// Version: 1.5.0 - x\n")))


if __name__ == "__main__":
    unittest.main()

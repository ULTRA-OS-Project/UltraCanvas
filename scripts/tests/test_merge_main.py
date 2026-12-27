#!/usr/bin/env python3
"""scripts/merge_main.py: the rules that resolve a merge of main by
themselves - both sides' Version entries in one header history, a translated
catalogue key by key - and the whole run in a repository made for the test.
Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import importlib.util
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

SCRIPT = Path(__file__).resolve().parent.parent / "merge_main.py"
spec = importlib.util.spec_from_file_location("merge_main", SCRIPT)
merge = importlib.util.module_from_spec(spec)
sys.modules["merge_main"] = merge
spec.loader.exec_module(merge)

HEADER = """// include/Thing.h
// A thing.
{history}// Version: 1.4.0 - the first thing
// Version: 1.3.0 - before it, with a second line
//                  of text under it
// Last Modified: {date}
// Author: UltraCanvas Framework
#pragma once

int First();
{middle}
int Last();
{tail}"""


def header(history="", date="2026-12-01", middle="", tail=""):
    return HEADER.format(history=history, date=date, middle=middle, tail=tail)


class History(unittest.TestCase):
    def test_entries_with_their_continuation_lines(self):
        lines = header("// Version: 1.5.0 - new\n//                  and more\n").splitlines(True)
        start, end, entries = merge.history(lines)
        self.assertEqual(start, 2)
        self.assertEqual(len(entries), 3)
        self.assertEqual(len(entries[0]), 2)       # the entry and its second line
        self.assertEqual(len(entries[2]), 2)
        self.assertTrue(lines[end].startswith("// Last Modified"))

    def test_a_file_without_history(self):
        self.assertIsNone(merge.history(["#pragma once\n", "int x;\n"]))

    def test_other_comment_styles(self):
        lines = ["# tool.py\n", "# Version: 0.2 - second\n", "#   more\n", "# Version: 0.1 - first\n",
                 "import os\n"]
        _, end, entries = merge.history(lines)
        self.assertEqual([merge.version_of(e) for e in entries], [[0, 2], [0, 1]])
        self.assertEqual(end, 4)


def entry(version, text="x"):
    return (f"// Version: {version} - {text}\n",)


class Replay(unittest.TestCase):
    def numbers(self, entries):
        return [".".join(map(str, merge.version_of(e))) for e in entries]

    def test_already_above_mains_newest_stays(self):
        out, renamed = merge.replay([entry("2.0.0")], [1, 4, 0], [1, 5, 0])
        self.assertEqual(self.numbers(out), ["2.0.0"])
        self.assertEqual(renamed, [])

    def test_the_same_number_on_both_sides(self):
        # both took 1.5.0; this branch then a patch on it
        out, renamed = merge.replay([entry("1.5.1"), entry("1.5.0")], [1, 4, 0], [1, 5, 0])
        self.assertEqual(self.numbers(out), ["1.6.1", "1.6.0"])
        self.assertEqual(renamed, [("1.5.0", "1.6.0"), ("1.5.1", "1.6.1")])

    def test_a_patch_stays_a_patch(self):
        out, _ = merge.replay([entry("0.10.5")], [0, 10, 4], [0, 14, 0])
        self.assertEqual(self.numbers(out), ["0.14.1"])

    def test_two_minor_steps_under_a_newer_main(self):
        out, _ = merge.replay([entry("1.20.0"), entry("1.19.0")], [1, 18, 0], [1, 21, 0])
        self.assertEqual(self.numbers(out), ["1.23.0", "1.22.0"])

    def test_the_text_and_continuation_lines_are_kept(self):
        mine = ("// Version: 1.5.0 - mine\n", "//                  second line\n")
        out, _ = merge.replay([mine], [1, 4, 0], [1, 5, 0])
        self.assertEqual(out[0], ("// Version: 1.6.0 - mine\n", "//                  second line\n"))


class MergeHistory(unittest.TestCase):
    def test_both_added_an_entry_and_a_date(self):
        base = header()
        ours = header("// Version: 1.5.0 - ours\n", date="2026-12-12",
                      tail="int OursAtTheEnd();\n")
        theirs = header("// Version: 1.5.0 - theirs\n//                  on two lines\n",
                        date="2026-12-13", middle="int TheirsInTheMiddle();")
        merged, conflicts, renamed = merge.merge_history(base, ours, theirs)
        self.assertEqual(conflicts, 0)
        self.assertEqual(renamed, [("1.5.0", "1.6.0")])
        lines = merged.splitlines()
        self.assertEqual(lines[2], "// Version: 1.6.0 - ours")       # this branch's on top
        self.assertEqual(lines[3], "// Version: 1.5.0 - theirs")
        self.assertEqual(lines[4], "//                  on two lines")
        self.assertEqual(lines[5], "// Version: 1.4.0 - the first thing")
        self.assertIn("// Last Modified: 2026-12-13", lines)          # the later date
        self.assertIn("int TheirsInTheMiddle();", lines)              # both sides' code
        self.assertIn("int OursAtTheEnd();", lines)
        self.assertNotIn("<<<<<<<", merged)

    def test_a_real_conflict_in_the_code_is_left_alone(self):
        base = header()
        ours = header("// Version: 1.4.1 - ours\n").replace("int Last();", "long Last();")
        theirs = header("// Version: 1.5.0 - theirs\n").replace("int Last();", "short Last();")
        merged, conflicts, _ = merge.merge_history(base, ours, theirs)
        self.assertEqual(conflicts, 1)
        self.assertIn("// Version: 1.5.1 - ours\n// Version: 1.5.0 - theirs\n", merged)
        self.assertEqual(merged.count("<<<<<<<"), 1)
        self.assertIn("long Last();", merged)
        self.assertIn("short Last();", merged)

    def test_a_rewritten_old_entry_is_not_this_rules(self):
        base = header()
        ours = header("// Version: 1.5.0 - ours\n")
        theirs = header("// Version: 1.5.0 - theirs\n").replace("the first thing", "reworded")
        self.assertIsNone(merge.merge_history(base, ours, theirs))

    def test_a_file_without_history_is_not_this_rules(self):
        self.assertIsNone(merge.merge_history("a\n", "a\nb\n", "a\nc\n"))


ENGLISH = {"@language": "en", "Apple": "Apple", "Bread": "Bread", "Cheese": "Cheese",
           "Date": "Date", "Egg": "Egg"}


class MergeCatalogue(unittest.TestCase):
    def test_both_sides_added_keys_next_to_each_other(self):
        base = {"@language": "de", "Apple": "Apfel", "Egg": "Ei"}
        ours = {"@language": "de", "Apple": "Apfel", "Cheese": "Käse", "Egg": "Ei"}
        theirs = {"@language": "de", "Apple": "Apfel", "Bread": "Brot", "Date": "Dattel", "Egg": "Ei"}
        merged, conflicts = merge.merge_catalogue(base, ours, theirs, ENGLISH)
        self.assertEqual(conflicts, [])
        self.assertEqual(list(merged), ["@language", "Apple", "Bread", "Cheese", "Date", "Egg"])
        self.assertEqual(merged["Cheese"], "Käse")

    def test_a_key_removed_on_one_side_goes(self):
        base = {"Apple": "Apfel", "Bread": "Brot", "Egg": "Ei"}
        ours = {"Apple": "Apfel", "Egg": "Ei"}                      # dropped Bread
        theirs = {"Apple": "Apfel", "Bread": "Brot", "Date": "Dattel", "Egg": "Ei"}
        merged, conflicts = merge.merge_catalogue(base, ours, theirs, ENGLISH)
        self.assertEqual(conflicts, [])
        self.assertEqual(list(merged), ["Apple", "Date", "Egg"])

    def test_a_translation_changed_on_one_side_is_taken(self):
        base = {"Apple": "Apfel", "Egg": "Ei"}
        ours = {"Apple": "Der Apfel", "Egg": "Ei"}
        theirs = {"Apple": "Apfel", "Egg": "Das Ei"}
        merged, conflicts = merge.merge_catalogue(base, ours, theirs, ENGLISH)
        self.assertEqual(conflicts, [])
        self.assertEqual(merged, {"Apple": "Der Apfel", "Egg": "Das Ei"})

    def test_both_changed_one_key_differently(self):
        base = {"Apple": "Apfel"}
        merged, conflicts = merge.merge_catalogue(base, {"Apple": "Der Apfel"},
                                                  {"Apple": "Ein Apfel"}, ENGLISH)
        self.assertEqual(conflicts, ["Apple"])

    def test_both_added_the_same_key_the_same_way(self):
        merged, conflicts = merge.merge_catalogue({}, {"Bread": "Brot"}, {"Bread": "Brot"}, ENGLISH)
        self.assertEqual((merged, conflicts), ({"Bread": "Brot"}, []))

    def test_plural_forms_are_values_like_any_other(self):
        plural = {"one": "{0} Ei", "other": "{0} Eier"}
        merged, conflicts = merge.merge_catalogue({"Apple": "Apfel"},
                                                  {"Apple": "Apfel", "Egg": plural},
                                                  {"Apple": "Apfel", "Bread": "Brot"}, ENGLISH)
        self.assertEqual(conflicts, [])
        self.assertEqual(merged["Egg"], plural)
        self.assertEqual(list(merged), ["Apple", "Bread", "Egg"])

    def test_a_key_english_lacks_stays_behind_its_neighbour(self):
        base = {"Apple": "Apfel", "Egg": "Ei"}
        ours = {"Apple": "Apfel", "Old text": "Alter Text", "Egg": "Ei"}
        theirs = {"Apple": "Apfel", "Bread": "Brot", "Egg": "Ei"}
        merged, _ = merge.merge_catalogue(base, ours, theirs, ENGLISH)
        self.assertEqual(list(merged), ["Apple", "Old text", "Bread", "Egg"])

    def test_without_english_mains_order_is_kept(self):
        base = {"Egg": "Ei", "Apple": "Apfel"}
        ours = {"Egg": "Ei", "Cheese": "Käse", "Apple": "Apfel"}
        theirs = {"Egg": "Ei", "Apple": "Apfel", "Bread": "Brot"}
        merged, _ = merge.merge_catalogue(base, ours, theirs)
        self.assertEqual(list(merged), ["Egg", "Cheese", "Apple", "Bread"])

    def test_written_as_the_catalogues_are(self):
        self.assertEqual(merge.dump_catalogue({"@language": "de", "Egg": "Ei – groß"}),
                         '{\n  "@language": "de",\n  "Egg": "Ei – groß"\n}\n')


def run(*args, cwd):
    subprocess.run(args, cwd=cwd, check=True, capture_output=True)


class Duplicates(unittest.TestCase):
    """Two branches that each add one text to a catalogue out of sorted
    order: git merges both lines in, and nothing conflicts."""

    def test_the_later_entry_stays_and_the_file_keeps_its_order(self):
        text = ('{\n  "@language": "de",\n  "Save": "Speichern",\n  "Interlaced": "Zeilensprung",\n'
                '  "Cancel": "Abbrechen",\n  "Interlaced": "Interlaced"\n}\n')
        fixed, twice = merge.without_duplicates(text)
        self.assertEqual(twice, [("Interlaced", "Zeilensprung", "Interlaced")])
        self.assertEqual(fixed, '{\n  "@language": "de",\n  "Save": "Speichern",\n  "Interlaced": "Interlaced",\n'
                                '  "Cancel": "Abbrechen"\n}\n')

    def test_a_clean_catalogue_and_a_conflicted_one_are_left_alone(self):
        clean = '{\n  "Save": "Speichern"\n}\n'
        self.assertEqual(merge.without_duplicates(clean), (clean, []))
        conflicted = '{\n<<<<<<< ours\n  "Save": "a",\n=======\n  "Save": "b",\n>>>>>>> theirs\n}\n'
        self.assertEqual(merge.without_duplicates(conflicted), (conflicted, []))


class WholeRun(unittest.TestCase):
    """A repository with a main branch and a work branch that main overtook."""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.repo = self.folder.name
        self.before = os.getcwd()
        run("git", "init", "-q", "-b", "main", cwd=self.repo)
        run("git", "config", "user.email", "test@example.com", cwd=self.repo)
        run("git", "config", "user.name", "Test", cwd=self.repo)
        self.write("include/Thing.h", header())
        self.write("llms.txt", "generated: base\n")
        self.catalogue("en", ENGLISH_BASE)
        self.catalogue("de", {"@language": "de", "Apple": "Apfel", "Egg": "Ei"})
        self.commit("base")
        run("git", "checkout", "-q", "-b", "work", cwd=self.repo)
        os.chdir(self.repo)

    def tearDown(self):
        os.chdir(self.before)
        self.folder.cleanup()

    def write(self, path, text):
        full = Path(self.repo, path)
        full.parent.mkdir(parents=True, exist_ok=True)
        full.write_text(text, encoding="utf-8")

    def read(self, path):
        return Path(self.repo, path).read_text(encoding="utf-8")

    def catalogue(self, language, content):
        self.write(f"media/locale/{language}/App.json", merge.dump_catalogue(content))

    def commit(self, subject):
        run("git", "add", "-A", cwd=self.repo)
        run("git", "commit", "-q", "-m", subject, cwd=self.repo)

    def both_sides(self, ours_code=None, theirs_code=None):
        """work adds Cheese, main adds Bread - in the header history, in both
        catalogues and in the generated file."""
        ours = header("// Version: 1.5.0 - cheese\n", date="2026-12-12", tail="int Cheese();\n")
        self.write("include/Thing.h", ours_code(ours) if ours_code else ours)
        self.write("llms.txt", "generated: on the branch\n")
        self.catalogue("en", dict(ENGLISH_BASE, Cheese="Cheese"))
        self.catalogue("de", {"@language": "de", "Apple": "Apfel", "Cheese": "Käse", "Egg": "Ei"})
        self.commit("work: cheese")
        run("git", "checkout", "-q", "main", cwd=self.repo)
        theirs = header("// Version: 1.5.0 - bread\n", date="2026-12-13", middle="int Bread();")
        self.write("include/Thing.h", theirs_code(theirs) if theirs_code else theirs)
        self.write("llms.txt", "generated: on main\n")
        self.catalogue("en", dict(ENGLISH_BASE, Bread="Bread"))
        self.catalogue("de", {"@language": "de", "Apple": "Apfel", "Bread": "Brot", "Egg": "Ei"})
        self.commit("main: bread")
        run("git", "checkout", "-q", "work", cwd=self.repo)

    def rebuild(self, paths, report):
        """Stands in for scripts/extract_ui_strings.py, which reads this
        repository's own sources: the English catalogue with both keys."""
        self.rebuilt_while_conflicted = [p for p in merge.conflicted_files()
                                         if not p.startswith("media/locale/")]
        self.catalogue("en", {"@language": "en", "Apple": "Apple", "Bread": "Bread",
                              "Cheese": "Cheese", "Egg": "Egg"})
        for path in paths:
            run("git", "add", "--", path, cwd=self.repo)
        return list(paths)

    def merge_main(self, *args):
        out = io.StringIO()
        with mock.patch.object(sys, "argv", ["merge_main.py", "--base", "main", "--no-fetch", *args]), \
                mock.patch.object(merge, "rebuild_english", self.rebuild), redirect_stdout(out):
            code = merge.main()
        return code, out.getvalue()

    def test_everything_a_rule_resolves(self):
        self.both_sides()
        code, out = self.merge_main("-m", "Merge main into the cheese branch, and take the bread")
        self.assertEqual(code, 0, out)
        self.assertEqual(merge.conflicted_files(), [])
        thing = self.read("include/Thing.h")
        self.assertIn("// Version: 1.6.0 - cheese\n// Version: 1.5.0 - bread\n// Version: 1.4.0", thing)
        self.assertIn("// Last Modified: 2026-12-13", thing)
        self.assertIn("int Bread();", thing)
        self.assertIn("int Cheese();", thing)
        self.assertIn("1.5.0 is now 1.6.0", out)
        self.assertEqual(self.read("llms.txt"), "generated: on main\n")
        german = json.loads(self.read("media/locale/de/App.json"))
        self.assertEqual(list(german), ["@language", "Apple", "Bread", "Cheese", "Egg"])
        self.assertEqual(german["Cheese"], "Käse")
        log = subprocess.run(["git", "log", "-1", "--format=%s %p"], cwd=self.repo,
                             capture_output=True, text=True).stdout.split()
        self.assertEqual(log[0], "Merge")
        self.assertEqual(len(log[-2:]), 2)          # a merge commit: two parents
        status = subprocess.run(["git", "status", "--porcelain"], cwd=self.repo,
                                capture_output=True, text=True).stdout
        self.assertEqual(status, "")

    def test_without_a_message_the_merge_is_left_staged(self):
        self.both_sides()
        code, out = self.merge_main()
        self.assertEqual(code, 0, out)
        self.assertTrue(merge.merging())
        self.assertEqual(merge.conflicted_files(), [])

    def test_a_real_conflict_is_left_and_the_run_finishes_afterwards(self):
        self.both_sides(ours_code=lambda t: t.replace("int Last();", "long Last();"),
                        theirs_code=lambda t: t.replace("int Last();", "short Last();"))
        code, out = self.merge_main()
        self.assertEqual(code, 1, out)
        self.assertEqual(merge.conflicted_files(),
                         ["include/Thing.h", "media/locale/de/App.json", "media/locale/en/App.json"])
        thing = self.read("include/Thing.h")
        self.assertEqual(thing.count("<<<<<<<"), 1)             # the history is settled
        self.assertIn("// Version: 1.6.0 - cheese\n// Version: 1.5.0 - bread\n", thing)
        self.assertIn("wait for the source files", out)

        # the person decides the one real conflict; the second run does the rest
        resolved = []
        skipping = False
        for line in thing.splitlines(keepends=True):
            if line.startswith("<<<<<<<"):
                continue
            if line.startswith("======="):
                skipping = True
                continue
            if line.startswith(">>>>>>>"):
                skipping = False
                continue
            if not skipping:
                resolved.append(line)
        self.write("include/Thing.h", "".join(resolved))
        run("git", "add", "include/Thing.h", cwd=self.repo)
        code, out = self.merge_main()
        self.assertEqual(code, 0, out)
        self.assertIn("going on with the merge in progress", out)
        self.assertEqual(self.rebuilt_while_conflicted, [])     # English waited for the sources
        self.assertEqual(merge.conflicted_files(), [])
        german = json.loads(self.read("media/locale/de/App.json"))
        self.assertEqual(list(german), ["@language", "Apple", "Bread", "Cheese", "Egg"])
        self.assertIn("long Last();", self.read("include/Thing.h"))

    def test_nothing_to_merge(self):
        code, out = self.merge_main()
        self.assertEqual(code, 0)
        self.assertIn("nothing to merge", out)

    def test_uncommitted_changes_stop_it(self):
        self.both_sides()
        self.write("include/Thing.h", "edited\n")
        code, out = self.merge_main()
        self.assertEqual(code, 2)
        self.assertIn("uncommitted changes", out)
        self.assertFalse(merge.merging())


ENGLISH_BASE = {"@language": "en", "Apple": "Apple", "Egg": "Egg"}


if __name__ == "__main__":
    unittest.main()

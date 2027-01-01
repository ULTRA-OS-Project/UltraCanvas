#!/usr/bin/env python3
"""scripts/file_history.py: the histories beside the sources, not in their heads."""
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPTS = os.path.dirname(HERE)
sys.path.insert(0, SCRIPTS)
import file_history as fh  # noqa: E402

V = "Version"       # so that this file's own lines are not taken for a history
HEAD = f"""// core/Thing.cpp
// What it is
// {V}: 1.2.0 - a second line
//                   goes on here
// {V}: 1.1.0
// {V}: 1.0.0
// Last Modified: 2026-12-30
// V1.1.0: said further down
//   in the old way
// Author: UltraCanvas Framework
#include "Thing.h"
// {V}: 9.9.9 is code's own comment
int Thing() {{ return 1; }}
"""


class Heads(unittest.TestCase):
    def test_the_history_leaves_and_the_rest_stays(self):
        rest, entries, date = fh.split_head("core/Thing.cpp", HEAD)
        self.assertEqual(entries, [("1.2.0", "a second line goes on here"),
                                   ("1.1.0", "said further down in the old way"), ("1.0.0", "")])
        self.assertEqual(date, "2026-12-30")
        self.assertEqual(rest, "// core/Thing.cpp\n// What it is\n// Author: UltraCanvas Framework\n"
                               f"#include \"Thing.h\"\n// {V}: 9.9.9 is code's own comment\n"
                               "int Thing() { return 1; }\n")

    def test_twice_changes_nothing_more(self):
        rest = fh.split_head("core/Thing.cpp", HEAD)[0]
        self.assertEqual(fh.split_head("core/Thing.cpp", rest), (rest, [], None))

    def test_other_comments(self):
        for path, text, want in (
                ("a.cmake", f"# a.cmake\n# {V}: 0.2 - x\n#    more\nset(A 1)\n", "# a.cmake\nset(A 1)\n"),
                ("a.sh", f"#!/bin/sh\n# {V}: 1.0.1 - x\necho\n", "#!/bin/sh\necho\n"),
                ("a.rs", f"// a.rs\n// {V}: 0.1.0\nuse std;\n", "// a.rs\nuse std;\n"),
                ("a.nsi", f"; a.nsi\n;\n; {V}: 0.2 - x\n;   more\nUnicode true\n", "; a.nsi\n;\nUnicode true\n"),
                ("a.mjs", f"#!/usr/bin/env node\n// {V}: 1.0.1 - x\nrun();\n", "#!/usr/bin/env node\nrun();\n"),
                ("a.py", f'#!/usr/bin/env python3\n"""a\nb\n"""\n# {V}: 1.0.1 - x\nrun()\n',
                 '#!/usr/bin/env python3\n"""a\nb\n"""\nrun()\n'),
                ("b.py", f'"""b"""\n\n# {V}: 1.0.1 - x\n#    more\nrun()\n', '"""b"""\n\nrun()\n'),
                ("a.h", f"#pragma once\n// {V}: 1.0.1 - x\nint a;\n", "#pragma once\nint a;\n"),
                ("a.c", f"/* a.c\n * {V}: 0.1.0\n * Author: U\n */\nint a;\n", "/* a.c\n * Author: U\n */\nint a;\n"),
                ("a.cpp", f"// a.cpp\r\n// {V}: 1.0.1 - x\r\nint a;\r\n", "// a.cpp\r\nint a;\r\n")):
            rest, entries, _date = fh.split_head(path, text)
            self.assertEqual(rest, want, path)
            self.assertEqual(len(entries), 1, path)

    def test_in_a_text_without_marks(self):
        for path, text, want in (
                ("a.py", f'"""What\n\n{V}: 0.2.0 - one\n                 two\n{V}: 0.1.0\n"""\n\nrun()\n',
                 '"""What\n"""\n\nrun()\n'),
                ("b.py", f'"""What\n\n{V}: 0.2.0 - one two\n{V}: 0.1.0\n\nMore"""\n', '"""What\n\nMore"""\n'),
                ("c.py", f'"""What\n\n{V}: 0.2.0 - one two\n{V}: 0.1.0"""\nrun()\n', '"""What"""\nrun()\n'),
                ("a.css", f"/* What\n   it is\n\n   {V}: 0.2.0 - one\n         two\n   {V}: 0.1.0 */\na {{}}\n",
                 "/* What\n   it is */\na {}\n"),
                ("a.js", f"/* What\n\n   {V}: 0.2.0 - one two\n   {V}: 0.1.0\n*/\nrun();\n", "/* What\n*/\nrun();\n")):
            rest, entries, _date = fh.split_head(path, text)
            self.assertEqual(rest, want, path)
            self.assertEqual(entries, [("0.2.0", "one two"), ("0.1.0", "")], path)
            self.assertEqual(fh.split_head(path, rest), (rest, [], None), path)

    def test_what_is_no_head_is_left_alone(self):
        for path, text in (("a.md", f"# {V}: 1.0\n"), ("notes.txt", f"# {V}: 1.0\n"),
                           ("a.cpp", f"int a;\n// {V}: 1.0.0 - x\n"),
                           ("a.py", f'"""a\nLook for `{V}: 1.0.0`\n"""\n'),
                           ("d.py", f'run("""\n{V}: 1.0.0\n""")\n'),
                           ("b.py", f'"""a\n# {V}: 1.0.0\n'),
                           ("c.py", f'run()\n"""a"""\n# {V}: 1.0.0\n')):
            self.assertEqual(fh.split_head(path, text), (text, [], None), path)


class Pending(unittest.TestCase):
    def test_sections_share_a_text(self):
        sections, errors = fh.parse_pending("## a.h\n## a.cpp\none\ntwo\n\n## b.h\nthree\n")
        self.assertEqual(sections, [(["a.h", "a.cpp"], "one two"), (["b.h"], "three")])
        self.assertEqual(errors, [])

    def test_what_cannot_be_read_is_said(self):
        self.assertTrue(fh.parse_pending("text\n")[1])
        self.assertTrue(fh.parse_pending("## a.h\n")[1])
        self.assertTrue(fh.parse_pending("# a.h\ntext\n")[1])

    def test_numbers(self):
        self.assertEqual(fh.next_number("1.17.1"), "1.17.2")
        self.assertEqual(fh.next_number("0.9"), "0.10")


class Repository(unittest.TestCase):
    """The way of a note, and of a branch from before, through git."""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.before = os.getcwd()
        self.addCleanup(os.chdir, self.before)
        os.chdir(self.folder.name)
        self.git("init", "-q", "-b", "main")
        self.git("config", "user.name", "t")
        self.git("config", "user.email", "t@example.com")
        self.git("config", "commit.gpgsign", "false")
        self.put("core/Thing.cpp", HEAD)
        self.put("core/Plain.cpp", f"// core/Plain.cpp\n// {V}: 1.0.0\nint p;\n")
        self.commit("start")

    def git(self, *args, ok=True):
        r = subprocess.run(["git", *args], capture_output=True, text=True)
        if ok:
            self.assertEqual(r.returncode, 0, r.stderr + r.stdout)
        return r.stdout

    def put(self, path, text):
        fh.write(path, text)

    def commit(self, message):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", message)

    def run_script(self, *args, script="file_history.py"):
        return subprocess.run([sys.executable, os.path.join(SCRIPTS, script), *args],
                              capture_output=True, text=True)

    def move(self):
        """main takes the histories out of the files."""
        self.put("FileHistory/README.md", "the rule\n")
        self.git("add", "-A")
        r = self.run_script("fold", "--date", "2026-12-31")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.commit("the histories beside the sources")

    def test_the_move(self):
        self.move()
        self.assertEqual(fh.read("FileHistory/core/Thing.cpp.md"),
                         "# core/Thing.cpp\n\n- **1.2.0** (2026-12-30) a second line goes on here\n"
                         "- **1.1.0** said further down in the old way\n- **1.0.0**\n")
        self.assertNotIn("1.2.0", fh.read("core/Thing.cpp"))
        self.assertEqual(fh.read("core/Plain.cpp"), "// core/Plain.cpp\nint p;\n")
        self.assertFalse(os.path.exists("FileHistory/core/Plain.cpp.md"))      # it never had a note

    def test_a_note_is_numbered_on_main(self):
        self.move()
        self.git("checkout", "-q", "-b", "claude/new-thing-12")
        r = self.run_script("note", "core/Thing.cpp", "core/Plain.cpp", "-m", "a new thing")
        self.assertEqual(r.returncode, 0, r.stdout)
        self.assertTrue(os.path.exists("FileHistory/pending/new-thing-12.md"))
        self.commit("a new thing")
        self.assertEqual(self.run_script("check", "--base", "main").returncode, 0)
        self.assertIn("(pending, new-thing-12.md) a new thing", self.run_script("show", "core/Thing.cpp").stdout)
        self.assertEqual(self.run_script("fold", "--date", "2027-01-02").returncode, 0)
        self.assertFalse(os.path.exists("FileHistory/pending/new-thing-12.md"))
        self.assertIn("\n- **1.2.1** (2027-01-02) a new thing\n- **1.2.0**", fh.read("FileHistory/core/Thing.cpp.md"))
        self.assertIn("- **1.0.1** (2027-01-02) a new thing\n", fh.read("FileHistory/core/Plain.cpp.md"))

    def test_check_refuses(self):
        self.move()
        self.git("checkout", "-q", "-b", "wrong")
        self.put("core/Thing.cpp", f"// core/Thing.cpp\n// {V}: 1.3.0 - as before\nint t;\n")
        self.put("FileHistory/core/Thing.cpp.md", "# core/Thing.cpp\n\n- **1.3.0** by hand\n")
        self.put("FileHistory/pending/x.md", "## core/Gone.cpp\nno such file\n")
        self.commit("wrong three times")
        r = self.run_script("check", "--base", "main")
        self.assertEqual(r.returncode, 1)
        self.assertEqual(r.stdout.count("::error::"), 3, r.stdout)

    def test_check_reads_past_pictures_and_other_encodings(self):
        self.move()
        self.git("checkout", "-q", "-b", "pictures")
        os.makedirs("media", exist_ok=True)
        with open("media/a.png", "wb") as handle:
            handle.write(b"\x89PNG\r\n\x1a\n\x00\xff")
        with open("core/Latin.cpp", "wb") as handle:
            handle.write("// core/Latin.cpp\n// gr\u00f6\u00dfer\nint l;\n".encode("latin-1"))
        self.put("core/Late.cpp", f"// core/Late.cpp\n// {V}: 1.1.0 - as before\nint t;\n")
        self.commit("a picture, a file in Latin-1, and a line that is refused")
        r = self.run_script("check", "--base", "main")
        self.assertEqual(r.stderr, "")
        self.assertEqual(r.returncode, 1)
        self.assertEqual(r.stdout.count("::error::"), 1, r.stdout)
        self.assertIn("core/Late.cpp", r.stdout)

    def branch_from_before(self):
        """A branch that wrote into the head of a file, and added one with a head."""
        self.git("checkout", "-q", "-b", "claude/old-way-7")
        self.put("core/Thing.cpp", HEAD.replace(f"// {V}: 1.2.0", f"// {V}: 1.3.0 - the old way\n// {V}: 1.2.0", 1)
                 .replace("2026-12-30", "2026-12-31").replace("return 1", "return 2"))
        self.put("core/New.cpp", f"// core/New.cpp\n// {V}: 1.1.0 - more\n// {V}: 1.0.0\nint n;\n")
        self.commit("the old way")
        self.git("checkout", "-q", "main")
        self.move()

    def test_a_branch_from_before_takes_main_in(self):
        self.branch_from_before()
        self.git("checkout", "-q", "claude/old-way-7")
        r = self.run_script("--no-fetch", "--base", "main", "-m", "Merge main", script="merge_main.py")
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        thing = fh.read("core/Thing.cpp")
        self.assertNotIn("1.3.0", thing)
        self.assertIn("return 2", thing)
        self.assertEqual(fh.read("core/New.cpp"), "// core/New.cpp\nint n;\n")
        self.assertEqual(fh.read("FileHistory/pending/old-way-7.md"),
                         "## core/Thing.cpp\nthe old way\n\n## core/New.cpp\nmore\n")
        self.assertEqual(self.git("status", "--porcelain"), "")
        self.assertEqual(self.run_script("check", "--base", "main").returncode, 0)

    def test_such_a_branch_and_the_string_of_a_python_file(self):
        text = f'"""What\n\n{V}: 0.2.0 - a plan\n{V}: 0.1.0\n"""\nplan = 1\n'
        self.put("core/plan.py", text)
        self.commit("a plan")
        self.git("checkout", "-q", "-b", "claude/old-way-8")
        self.put("core/plan.py", text.replace(f"{V}: 0.2.0", f"{V}: 0.3.0 - asked\n{V}: 0.2.0").replace("= 1", "= 2"))
        self.commit("asked")
        self.git("checkout", "-q", "main")
        self.move()
        self.git("checkout", "-q", "claude/old-way-8")
        r = self.run_script("--no-fetch", "--base", "main", "-m", "Merge main", script="merge_main.py")
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertEqual(fh.read("core/plan.py"), '"""What\n"""\nplan = 2\n')
        self.assertEqual(fh.read("FileHistory/pending/old-way-8.md"), "## core/plan.py\nasked\n")
        self.assertIn("**0.2.0** a plan", fh.read("FileHistory/core/plan.py.md"))

    def test_two_such_branches_do_not_conflict(self):
        self.branch_from_before()
        for name in ("one", "two"):
            self.git("checkout", "-q", "-b", name, "main")
            self.run_script("note", "core/Thing.cpp", "-m", f"thing {name}")
            self.commit(name)
        self.git("checkout", "-q", "main")
        self.git("merge", "-q", "--no-ff", "-m", "one", "one")
        self.git("merge", "-q", "--no-ff", "-m", "two", "two")
        self.run_script("fold", "--date", "2027-01-02")
        self.assertIn("- **1.2.2** (2027-01-02) thing two\n- **1.2.1** (2027-01-02) thing one\n",
                      fh.read("FileHistory/core/Thing.cpp.md"))

    def test_main_moves_what_an_old_branch_still_brought(self):
        self.branch_from_before()
        self.git("checkout", "-q", "main")
        self.put("core/New.cpp", f"// core/New.cpp\n// {V}: 1.1.0 - more\n// {V}: 1.0.0\nint n;\n")
        self.put("core/Thing.cpp", f"// core/Thing.cpp\n// {V}: 1.3.0 - the old way\n"
                                   f"// {V}: 1.2.0 - a second line goes on here\nint t;\n")
        self.commit("merged without a conflict")
        self.run_script("fold", "--date", "2027-01-02")
        self.assertEqual(fh.read("core/New.cpp"), "// core/New.cpp\nint n;\n")
        self.assertIn("- **1.1.0** more\n", fh.read("FileHistory/core/New.cpp.md"))
        history = fh.read("FileHistory/core/Thing.cpp.md")
        self.assertIn("- **1.2.1** (2027-01-02) the old way\n- **1.2.0**", history)
        self.assertEqual(history.count("a second line"), 1)


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""Which pull requests the Build leaves out as server packages alone
(ci_server_only.py), and that the script knows everything the applications and
their tests read of Server/.

    python3 -m unittest discover -s scripts/tests -v
"""
import json
import os
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SCRIPT = ROOT / "scripts" / "ci_server_only.py"
sys.path.insert(0, str(SCRIPT.parent))
import ci_server_only as server_only  # noqa: E402

PORTAL = "Server/UltraStorePortal/ultrastore_portal/"
NOTE = "Docs/UltraCanvas/changelog.d/a-change.md"


class Decision(unittest.TestCase):
    def only(self, *paths, labels=()):
        return server_only.decide(paths, labels)[0]

    def test_server_packages_and_what_goes_with_them(self):
        self.assertTrue(self.only("Server/FontMirror/fontmirror/signing.py"))
        self.assertTrue(self.only(PORTAL + "api/plans.py", "Server/UltraAIPool/README.md", NOTE,
                                  "Docs/Modules/UltraWin/changelog.d/x.md", "FileHistory/pending/x.md",
                                  ".github/workflows/ultrastore-portal.yml"))

    def test_what_the_build_reads_of_a_server(self):
        self.assertFalse(self.only("Server/ChatCubeRelay/chatcube_relay/app.py"))
        self.assertFalse(self.only("Server/FontMirror/README.md", PORTAL + "feedback/products.json"))
        self.assertTrue(self.only(PORTAL + "feedback/views.py"))

    def test_anything_else_is_built(self):
        server = "Server/UltraAIPool/ultraai_pool/app.py"
        for other in ("UltraCanvas/core/UltraCanvasUtils.cpp", "CMakeLists.txt", ".github/workflows/build.yml",
                      "scripts/ci_server_only.py", "Docs/UltraCanvas/CHANGELOG.md", "Docs/UltraStore/README.md",
                      "Servers/x.py", "Tests/Server/x.cpp", "Docs/changelog.d/x.cpp"):
            self.assertFalse(self.only(server, other), other)

    def test_notes_alone_and_nothing_at_all(self):
        self.assertFalse(self.only(NOTE))
        self.assertFalse(self.only())

    def test_a_label_asks_for_the_build(self):
        server = "Server/OAuthCallback/pyproject.toml"
        for label in ("ci:linux-x86_64", "ci:macos", "ci:distro", "ci:UltraFIBU", "CI:Macos"):
            self.assertFalse(self.only(server, labels=["bug", label]), label)
        self.assertTrue(self.only(server, labels=["bug", "ci:wasm", "ci:emulator", "ci:ios"]))


class Merge(unittest.TestCase):
    """The checkout GitHub makes for a pull request: its head merged into its
    base."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.git("init", "-q", "-b", "main")
        self.commit({"Server/FontMirror/a.py": "a\n", "core/App.cpp": "int a;\nint b;\nint c;\n"}, "the start")

    def git(self, *args):
        who = ["-c", "user.name=t", "-c", "user.email=t@example.org", "-c", "commit.gpgsign=false"]
        subprocess.run(["git", *who, *args], cwd=self.root, check=True, capture_output=True)

    def commit(self, files, subject):
        for path, text in files.items():
            (self.root / path).parent.mkdir(parents=True, exist_ok=True)
            (self.root / path).write_text(text)
        self.git("add", "-A")
        self.git("commit", "-q", "-m", subject)

    def merged(self):
        """`main` moves on, and the branch is merged into it as GitHub does."""
        self.git("checkout", "-q", "main")
        self.moves = getattr(self, "moves", 0) + 1
        self.commit({f"apps/Main{self.moves}.cpp": "int m;\n"}, "main moved on, with an application's file")
        self.git("merge", "-q", "--no-ff", "-m", "Merge the head into the base", "branch")

    def answer(self, *args, labels=()):
        done = subprocess.run([sys.executable, str(SCRIPT), *args], cwd=self.root, capture_output=True, text=True,
                              env=dict(os.environ, LABELS=json.dumps(list(labels))))
        self.assertEqual(done.returncode, 0, done.stderr)
        return done.stdout.strip()

    def test_every_commit_of_the_branch_counts_and_none_of_main(self):
        self.git("checkout", "-q", "-b", "branch")
        self.commit({"Server/FontMirror/a.py": "b\n"}, "one")
        self.commit({"Server/FontMirror/gr\u00f6\u00dfe.py": "c\n", NOTE: "- x\n"}, "two")
        self.merged()
        self.assertEqual(self.answer(), "server_only=true")
        self.assertEqual(self.answer(labels=["ci:macos"]), "server_only=false")
        self.git("checkout", "-q", "branch")
        self.assertEqual(self.answer("--base", "main~1"), "server_only=true")
        self.commit({"core/App.cpp": "int a;\n"}, "an application, in a commit of its own")
        self.commit({"Server/FontMirror/a.py": "d\n"}, "and a server again")
        self.merged()
        self.assertEqual(self.answer(), "server_only=false")

    def test_a_file_that_leaves_an_application_for_a_server(self):
        self.git("checkout", "-q", "-b", "branch")
        self.git("mv", "core/App.cpp", "Server/FontMirror/App.cpp")
        self.commit({}, "moved")
        self.merged()
        self.assertEqual(self.answer(), "server_only=false")

    def test_what_cannot_be_told_is_built(self):
        self.commit({"Server/FontMirror/a.py": "b\n"}, "no merge: an earlier commit would not be seen")
        self.assertEqual(self.answer(), "server_only=false")
        self.assertEqual(self.answer("--base", "no-such-branch"), "server_only=false")


class Repository(unittest.TestCase):
    """What the repository's own files read of Server/."""

    CODE = ("*CMakeLists.txt", "*.cmake", "*.in", "*.sh", "*.py", "*.c", "*.cpp", "*.h", "*.hpp", "*.mm",
            ".github/workflows/build.yml")

    def read(self):
        """(file, line number, path under Server/) outside of comments."""
        found = subprocess.run(
            ["git", "grep", "-nE", r"Server/|\"Server\"", "--", *self.CODE, ":!Server", ":!scripts/tests",
             ":!scripts/ci_server_only.py", ":!*third_party*"],
            cwd=ROOT, capture_output=True, text=True, check=True).stdout
        for line in found.splitlines():
            name, number, text = line.split(":", 2)
            comment = r"(^|\s)//.*" if name.endswith((".c", ".cpp", ".h", ".hpp", ".mm")) else r"(^|\s)#.*"
            text = re.sub(r'"Server"\s*/\s*"', '"Server/', re.sub(comment, "", text))
            for path in re.findall(r"(?<![\w-])Server/[\w./-]*", text):
                yield name, number, path.rstrip(".")

    def test_everything_the_build_reads_of_the_servers_is_known(self):
        readers = list(self.read())
        # It finds what is known to be read; without these it looks wrongly.
        self.assertTrue({"Tests/UltraIM/CMakeLists.txt", "Tests/ChatCubeRulesTest.cpp",
                         "Apps/UltraFeedback/CMakeLists.txt", ".github/workflows/build.yml"}
                        <= {name for name, _, _ in readers}, readers)
        for name, number, path in readers:
            with self.subTest(file=f"{name}:{number}"):
                self.assertTrue(server_only.read_by_the_build(path) or server_only.read_by_the_build(path + "/"),
                                f"{path} is read here: add it to READ_BY_THE_BUILD of scripts/ci_server_only.py, "
                                "or a pull request that changes it is merged without a build")

    def test_what_it_names_is_there(self):
        for path in server_only.READ_BY_THE_BUILD:
            self.assertTrue((ROOT / path).exists(), path)
        for path in server_only.SERVER_WORKFLOWS:
            self.assertIn("Server/", (ROOT / path).read_text(), path)


if __name__ == "__main__":
    unittest.main()

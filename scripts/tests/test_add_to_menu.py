"""Tests for scripts/add-to-menu.sh: the entries it writes start the package's
programs with the files they are given, name an icon that is there and can be
taken out again; entries of others stay. The program names and entries are the
repository's own, run through a small reader of the desktop entry format."""
import glob
import os
import re
import shutil
import subprocess
import tempfile
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PROGRAMS = ["Texter", "UltraFiler", "UltraAIApp", "UltraSnip", "UltraDesktop", "anchorpoint-cli"]


def write(path, text, mode=0o644):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    os.chmod(path, mode)


def groups(path):
    """{group: {key: value}}, the values' own escapes undone."""
    result, group = {}, None
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            if line.startswith("["):
                group = result.setdefault(line[1:-1], {})
            elif "=" in line and not line.startswith("#"):
                key, _, value = line.partition("=")
                assert key not in group, f"{key} twice in {path}"
                group[key] = re.sub(r"\\(.)", lambda m: {"s": " ", "n": "\n", "t": "\t"}.get(m[1], m[1]), value)
    return result


def argv(command, files=()):
    """Exec= as a desktop splits it: words, or double quotes with \\ before
    a quote, a backquote, a dollar and a backslash (shlex keeps the third)."""
    out = []
    for quoted, plain in re.findall(r'"((?:[^"\\]|\\.)*)"|(\S+)', command):
        word = re.sub(r"\\(.)", r"\1", quoted) if quoted else plain
        if word in ("%F", "%U"):
            out += files
        elif word in ("%f", "%u"):
            out += files[:1]
        else:
            out.append(word)
    return out


@unittest.skipIf(os.name == "nt", "a script for Linux desktops")
class AddToMenu(unittest.TestCase):
    def setUp(self):
        self.root = os.path.realpath(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root, True)
        self.data = os.path.join(self.root, "data")
        self.menu = os.path.join(self.data, "applications")
        self.package = self.make_package("UltraCanvas (1.0) it's & new")

    def make_package(self, name):
        """The part of package-linux.sh's layout the script sees."""
        package = os.path.join(self.root, name)
        for program in PROGRAMS:
            write(os.path.join(package, program), "#!/bin/sh\nprintf '%s|' \"$(basename \"$0\")\" \"$@\"\n", 0o755)
        for entry in glob.glob(os.path.join(REPO, "Apps", "*", "*.desktop")):
            fields = groups(entry)["Desktop Entry"]
            target = os.path.join(package, "share", "applications", os.path.basename(entry))
            os.makedirs(os.path.dirname(target), exist_ok=True)
            shutil.copy(entry, target)      # those of programs not built too: left out
            icon = os.path.join(REPO, "media", "appicon", fields["Icon"] + ".png")
            write(os.path.join(package, "share", "media", "appicon", os.path.basename(icon)), "png")
        shutil.copy(os.path.join(REPO, "scripts", "add-to-menu.sh"), package)
        return package

    def run_script(self, *arguments, package=None, **environment):
        env = dict(os.environ, XDG_DATA_HOME=self.data, XDG_DATA_DIRS=os.path.join(self.root, "system"), **environment)
        return subprocess.run(["sh", os.path.join(package or self.package, "add-to-menu.sh"), *arguments],
                              env=env, cwd="/", text=True, capture_output=True, timeout=30)

    def names(self):
        return sorted(os.listdir(self.menu)) if os.path.isdir(self.menu) else []

    def test_every_entry_starts_its_program(self):
        done = self.run_script()
        self.assertEqual((done.returncode, done.stderr), (0, ""))
        entries = [n for n in self.names() if n.endswith(".desktop")]
        self.assertEqual(entries, ["Texter.desktop", "UltraAI.desktop", "UltraDesktop.desktop", "UltraFiler.desktop",
                                   "UltraSnip.desktop", "anchorpoint-cli.desktop"])
        self.assertIn("added    UltraTexter", done.stdout)
        self.assertNotIn("UltraDesktop", done.stdout)       # NoDisplay: not in the menu one sees
        for name in entries:
            with self.subTest(name):
                made = groups(os.path.join(self.menu, name))
                shipped = groups(os.path.join(self.package, "share", "applications", name))
                fields = made["Desktop Entry"]
                program = shipped["Desktop Entry"]["TryExec"]
                self.assertEqual(fields["TryExec"], os.path.join(self.package, program))
                self.assertTrue(os.path.isfile(fields["Icon"]), fields["Icon"])
                for key, value in shipped["Desktop Entry"].items():
                    if key not in ("Exec", "TryExec", "Icon"):
                        self.assertEqual(fields[key], value)
                self.assertEqual(list(made), list(shipped))
                for group in made:
                    if "Exec" not in made[group] or name == "anchorpoint-cli.desktop":
                        continue
                    files = ["/tmp/a b.txt", "/tmp/c.txt"]
                    ran = subprocess.run(argv(made[group]["Exec"], files), text=True, capture_output=True, timeout=30)
                    expected = argv(shipped[group]["Exec"], files)
                    self.assertEqual(ran.stdout, "".join(word + "|" for word in expected))
                    self.assertEqual(ran.stderr, "")

    def test_a_program_named_inside_a_shell_command(self):
        self.assertEqual(self.run_script().returncode, 0)
        command = groups(os.path.join(self.menu, "anchorpoint-cli.desktop"))["Desktop Entry"]["Exec"]
        downloads = os.path.join(self.root, "Downloads")
        ran = subprocess.run(argv(command), input="\n", text=True, capture_output=True, timeout=30,
                             env=dict(os.environ, HOME=self.root, XDG_CONFIG_HOME=self.root, XDG_DOWNLOAD_DIR=downloads))
        self.assertTrue(ran.stdout.startswith(f"anchorpoint-cli|recv|--out|{downloads}|--listen|"), ran)

    @unittest.skipUnless(shutil.which("desktop-file-validate"), "desktop-file-validate is not installed")
    def test_the_entries_are_valid(self):
        self.assertEqual(self.run_script().returncode, 0)
        files = glob.glob(os.path.join(self.menu, "*.desktop"))
        checked = subprocess.run(["desktop-file-validate", *files], text=True, capture_output=True, timeout=30)
        self.assertEqual(checked.returncode, 0, checked.stdout)

    def test_remove_takes_only_its_own(self):
        other = "[Desktop Entry]\nType=Application\nName=Other\nExec=other\n"
        write(os.path.join(self.menu, "UltraFiler.desktop"), other)                             # the person's folder
        write(os.path.join(self.root, "system", "applications", "Texter.desktop"), other)       # the system's
        done = self.run_script()
        self.assertEqual(done.returncode, 0)
        self.assertEqual(done.stdout.count("kept"), 2)
        self.assertNotIn("Texter.desktop", self.names())
        self.assertIn("UltraAI.desktop", self.names())
        removed = self.run_script("--remove")
        self.assertEqual(removed.returncode, 0)
        self.assertEqual([n for n in self.names() if n.endswith(".desktop")], ["UltraFiler.desktop"])
        with open(os.path.join(self.menu, "UltraFiler.desktop"), encoding="utf-8") as f:
            self.assertEqual(f.read(), other)
        self.assertIn("None of", self.run_script("--remove").stdout)

    def test_a_newer_or_moved_package_takes_over(self):
        self.assertEqual(self.run_script().returncode, 0)
        before = self.names()
        newer = self.make_package("UltraCanvas 1.1")
        os.remove(os.path.join(newer, "UltraSnip"))         # no longer in the package
        shutil.rmtree(self.package)
        self.assertEqual(self.run_script(package=newer).returncode, 0)
        self.assertEqual(self.names(), [n for n in before if n != "UltraSnip.desktop"])
        entry = groups(os.path.join(self.menu, "UltraFiler.desktop"))["Desktop Entry"]
        self.assertEqual(entry["TryExec"], os.path.join(newer, "UltraFiler"))
        # The old one's --remove does not take the new one's.
        old = self.make_package("old")
        self.run_script("--remove", package=old)
        self.assertIn("UltraFiler.desktop", self.names())

    def test_a_folder_an_entry_cannot_name_is_refused(self):
        for name in ('a "quoted" one', "100%", "$HOME", "back`tick", "back\\slash"):
            with self.subTest(name):
                done = self.run_script(package=self.make_package(name))
                self.assertEqual(done.returncode, 1)
                self.assertIn("cannot name this folder", done.stderr)
                self.assertEqual(self.names(), [])

    def test_the_options(self):
        self.assertIn("--remove", self.run_script("--help").stdout)
        self.assertEqual(self.run_script("--rmeove").returncode, 2)
        self.assertEqual(self.names(), [])


if __name__ == "__main__":
    unittest.main()

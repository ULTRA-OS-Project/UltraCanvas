#!/usr/bin/env python3
"""Tests for scripts/windows_file_types.py: the file types the Windows
installers register.

Registering them - where another program has a type, after an update, after
uninstalling - is Windows/Installer/UltraCanvasFileTypes.nsh's part; the
"Install and uninstall the installer (Windows)" step of build.yml checks it.
"""

import os
import re
import sys
import tempfile
import unittest

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(REPO_ROOT, "scripts"))
import windows_file_types as types  # noqa: E402

# What Windows runs on a double-click, or refuses in a package.
RUN_BY_WINDOWS = {".bat", ".cmd", ".com", ".exe", ".hta", ".inf", ".js", ".jse", ".lnk", ".msi", ".ps1", ".reg",
                  ".scr", ".url", ".vbe", ".vbs", ".wsf", ".wsh"}


class WindowsFileTypes(unittest.TestCase):
    def setUp(self):
        self.programs = types.read_programs(REPO_ROOT)      # fails on a MimeType= without a row
        self.registered = types.registrations(self.programs, REPO_ROOT)

    def taker(self, extension, programs=None):
        taking = [r.program for r in types.registrations(programs or self.programs, REPO_ROOT)
                  if r.extension == extension and r.takes]
        self.assertEqual(len(taking), 1, extension)
        return taking[0]

    def test_markdown_opens_in_ultratexter(self):
        for extension in (".md", ".markdown", ".mkd"):
            row = [r for r in self.registered if r.program == "Texter" and r.extension == extension]
            self.assertEqual([(r.name, r.takes) for r in row], [("Markdown document", "own")])

    def test_one_program_takes_each_type(self):
        for extension in {r.extension for r in self.registered}:
            self.taker(extension)

    def test_the_first_on_ultra_os_takes_a_type(self):
        for extension, program in ((".csv", "UltraOffice"), (".docx", "UltraOffice"), (".svg", "UltraViewer"),
                                   (".png", "UltraViewer"), (".xar", "ArtCreator"), (".ttf", "UltraCharMap"),
                                   (".ultravideo", "UltraVideo"), (".json", "Texter")):
            self.assertEqual(self.taker(extension), program, extension)

    def test_alone_a_program_takes_what_another_comes_first_for(self):
        texter = [p for p in self.programs if p.exe == "Texter"]
        self.assertEqual(self.taker(".csv", texter), "Texter")

    def test_every_default_of_ultra_os_has_a_row(self):
        for mime in types.read_session_defaults(REPO_ROOT):
            if not mime.startswith("x-scheme-handler/"):
                self.assertIn(mime, types.EXTENSIONS)

    def test_an_extension_has_one_name(self):
        listed = [e for extensions, _ in types.EXTENSIONS.values() for e in extensions] + list(types.MORE_NAMES)
        self.assertEqual(sorted(listed), sorted(set(listed)))

    def test_nothing_windows_runs(self):
        self.assertEqual({r.extension for r in self.registered} & RUN_BY_WINDOWS, set())

    def test_the_class_names_are_valid(self):
        # A ProgID: at most 39 characters, letters, digits and periods.
        for r in self.registered:
            self.assertRegex(f"UltraCanvas.{r.program}{r.extension}", r"^[A-Za-z0-9.]{1,39}$")

    def test_a_program_with_only_folders_or_addresses_is_not_listed(self):
        self.assertEqual({"UltraFiler", "UltraStore"} & {p.exe for p in self.programs}, set())

    def test_the_list_names_only_what_is_packaged(self):
        with tempfile.TemporaryDirectory() as folder:
            for program in ("Texter", "UltraOffice"):
                open(os.path.join(folder, program + ".exe"), "wb").close()
            output = os.path.join(folder, "list.nsh")

            def listed(*more):
                sys.argv = ["windows_file_types.py", "--dist", folder, "--output", output, *more]
                with open(os.devnull, "w", encoding="utf-8") as quiet:
                    shown, sys.stdout = sys.stdout, quiet
                    try:
                        self.assertEqual(types.main(), 0)
                    finally:
                        sys.stdout = shown
                with open(output, encoding="utf-8") as f:
                    return f.read()

            both = listed()
            self.assertEqual(re.findall(r'UC_FILE_PROGRAM "(\w+)" "(\w+)"', both),
                             [("Texter", "UltraTexter"), ("UltraOffice", "UltraOffice")])
            self.assertIn('UC_FILE_TYPE "Texter" ".md" "Markdown document" "own"', both)
            self.assertNotIn("UltraOffice", listed("--app", "Texter"))
            self.assertNotIn("insertmacro", listed("--app", "UltraMail"))

    def test_nsis_quoting(self):
        self.assertEqual(types.nsis_string('5 $ "x"'), '5 $$ $\\"x$\\"')


if __name__ == "__main__":
    unittest.main()

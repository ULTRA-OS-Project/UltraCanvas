#!/usr/bin/env python3
"""Every Python script under scripts/ compiles with the Python that runs
this test.

.github/workflows/source-checks.yml runs this suite on ubuntu-22.04, whose
python3 is 3.10 - the same Python as the workflows that run these scripts
(llms-regenerate.yml, the build legs). Python 3.12 accepts syntax 3.10
refuses, such as a backslash inside an f-string's expression, so a script
can pass on a developer's machine and fail on the runner: on 2026-12-03 the
first llms-regenerate.yml run of generate_wiki.py stopped there, and with it
the regeneration of llms.txt on main. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import sys
import unittest
from pathlib import Path

SCRIPTS = Path(__file__).resolve().parent.parent


class ScriptsCompile(unittest.TestCase):
    def test_every_script_compiles(self):
        scripts = sorted(p for p in SCRIPTS.rglob("*.py") if "__pycache__" not in p.parts)
        self.assertTrue(scripts)
        failures = []
        for path in scripts:
            try:
                compile(path.read_text(encoding="utf-8"), str(path), "exec")
            except SyntaxError as error:
                failures.append(f"{path.relative_to(SCRIPTS.parent)}:{error.lineno}: {error.msg}")
        self.assertEqual(failures, [],
                         f"scripts that Python {sys.version_info.major}.{sys.version_info.minor} "
                         "cannot compile:\n" + "\n".join(failures))


if __name__ == "__main__":
    unittest.main()

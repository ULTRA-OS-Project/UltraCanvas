#!/usr/bin/env python3
"""What scripts/run_test_with_hang_report.py does: a program that ends in
time hands back its exit code; one that does not is ended with 124 after a
hang report; the debugger is lldb before gdb, none without either; lldb is
installed only under MSYS2 and not when turned off. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import importlib.util
import subprocess
import sys
import time
import unittest
from pathlib import Path
from unittest import mock

SCRIPT = Path(__file__).resolve().parent.parent / "run_test_with_hang_report.py"
spec = importlib.util.spec_from_file_location("run_test_with_hang_report", SCRIPT)
hang = importlib.util.module_from_spec(spec)
sys.modules["run_test_with_hang_report"] = hang
spec.loader.exec_module(hang)


class ExitCodes(unittest.TestCase):
    def test_a_program_that_ends_hands_back_its_code(self):
        code = hang.main(["x", "30", sys.executable, "-c", "import sys; sys.exit(3)"])
        self.assertEqual(code, 3)

    def test_a_program_that_hangs_is_ended_with_124(self):
        with mock.patch.object(hang, "report_stacks") as report:
            start = time.monotonic()
            code = hang.main(["x", "0.5", sys.executable, "-c", "import time; time.sleep(60)"])
            self.assertLess(time.monotonic() - start, 30)
        self.assertEqual(code, hang.TIMED_OUT)
        report.assert_called_once()

    def test_bad_arguments(self):
        self.assertEqual(hang.main(["x"]), 2)
        self.assertEqual(hang.main(["x", "soon", sys.executable]), 2)


class Debugger(unittest.TestCase):
    def test_lldb_before_gdb(self):
        found = {"lldb": "/bin/lldb", "gdb": "/bin/gdb"}
        command = hang.debugger_command(42, which=found.get)
        self.assertEqual(command[0], "/bin/lldb")
        self.assertIn("42", command)
        self.assertIn("thread backtrace all", command)

    def test_gdb_without_lldb(self):
        command = hang.debugger_command(42, which={"gdb": "/bin/gdb"}.get)
        self.assertEqual(command[0], "/bin/gdb")
        self.assertIn("thread apply all bt", command)

    def test_none_without_either(self):
        self.assertIsNone(hang.debugger_command(42, which={}.get))


class Install(unittest.TestCase):
    def run_ok(self, *args, **kwargs):
        return subprocess.CompletedProcess(args, 0)

    def test_installs_the_environments_lldb_under_msys2(self):
        calls = []
        ok = hang.install_debugger(env={"MINGW_PACKAGE_PREFIX": "mingw-w64-clang-x86_64"},
                                   run=lambda cmd, **kw: calls.append(cmd) or self.run_ok(),
                                   which={"pacman": "/usr/bin/pacman"}.get)
        self.assertTrue(ok)
        self.assertEqual(calls[0][-1], "mingw-w64-clang-x86_64-lldb")

    def test_not_outside_msys2_nor_when_turned_off(self):
        never = mock.Mock(side_effect=AssertionError("must not run"))
        which = {"pacman": "/usr/bin/pacman"}.get
        self.assertFalse(hang.install_debugger(env={}, run=never, which=which))
        self.assertFalse(hang.install_debugger(
            env={"MINGW_PACKAGE_PREFIX": "p", "ULTRACANVAS_HANG_REPORT_NO_INSTALL": "1"},
            run=never, which=which))


if __name__ == "__main__":
    unittest.main()

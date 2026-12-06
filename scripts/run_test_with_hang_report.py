#!/usr/bin/env python3
"""Runs a test program and, if it is still running after a deadline, prints
where every one of its threads stands before ending it.

    run_test_with_hang_report.py <seconds> <program> [arguments...]

The program's output is passed through unchanged and its exit code returned.
A program that outlives the deadline is attached to with a debugger (lldb,
else gdb, from PATH), each thread's call stack is printed, the program is
ended and the exit code is 124 (the code `timeout` uses).

Why: on Windows a test has hung after printing its last line and returning
from main (StartPageTest on PR #1480: "57 checks, 0 failures", then ctest's
1500 s timeout). A hang there is in the process's exit - a static destructor
or a DLL's unload - and nothing inside the process can report it: by then
every other thread, a watchdog included, has been ended by Windows. A
debugger attached from outside can, and its stacks name the call that never
returned.

No debugger on PATH: under MSYS2 (MINGW_PACKAGE_PREFIX set) the script
installs that environment's lldb with pacman first - only when a hang
happens, so a run without one costs nothing. ULTRACANVAS_HANG_REPORT_NO_INSTALL=1
turns that off.
"""
import os
import shutil
import subprocess
import sys

TIMED_OUT = 124


def debugger_command(pid, which=shutil.which):
    """The command that prints every thread's stack of process `pid` and
    detaches, with the first debugger found; None without one."""
    lldb = which("lldb")
    if lldb:
        return [lldb, "--batch", "-p", str(pid),
                "-o", "thread backtrace all",
                "-o", "process detach"]
    gdb = which("gdb")
    if gdb:
        return [gdb, "-batch", "-p", str(pid),
                "-ex", "thread apply all bt",
                "-ex", "detach"]
    return None


def install_debugger(env=os.environ, run=subprocess.run, which=shutil.which):
    """Under MSYS2, installs lldb for the current environment. True when
    pacman reported success."""
    prefix = env.get("MINGW_PACKAGE_PREFIX", "")
    if not prefix or env.get("ULTRACANVAS_HANG_REPORT_NO_INSTALL") == "1":
        return False
    pacman = which("pacman")
    if not pacman:
        return False
    print(f"hang report: installing {prefix}-lldb to look at the process", flush=True)
    try:
        result = run([pacman, "-S", "--noconfirm", "--needed", f"{prefix}-lldb"],
                     timeout=600)
    except (OSError, subprocess.TimeoutExpired) as error:
        print(f"hang report: pacman did not finish: {error}", flush=True)
        return False
    return result.returncode == 0


def report_stacks(pid):
    """Prints the call stacks of every thread of `pid`, as far as a debugger
    can be found to do it."""
    command = debugger_command(pid)
    if command is None and install_debugger():
        command = debugger_command(pid)
    if command is None:
        print("hang report: no debugger (lldb or gdb) on PATH; no stacks", flush=True)
        return
    print("hang report: " + " ".join(command), flush=True)
    try:
        subprocess.run(command, timeout=300, stdin=subprocess.DEVNULL)
    except (OSError, subprocess.TimeoutExpired) as error:
        print(f"hang report: the debugger did not finish: {error}", flush=True)


def main(argv):
    if len(argv) < 3:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        seconds = float(argv[1])
    except ValueError:
        print(f"not a number of seconds: {argv[1]}", file=sys.stderr)
        return 2
    process = subprocess.Popen(argv[2:])
    try:
        return process.wait(timeout=seconds)
    except subprocess.TimeoutExpired:
        pass
    sys.stdout.flush()
    print(f"\nhang report: {os.path.basename(argv[2])} still running after {seconds:g} s "
          f"(process {process.pid}); the stacks of its threads follow", flush=True)
    report_stacks(process.pid)
    process.kill()
    process.wait()
    return TIMED_OUT


if __name__ == "__main__":
    sys.exit(main(sys.argv))

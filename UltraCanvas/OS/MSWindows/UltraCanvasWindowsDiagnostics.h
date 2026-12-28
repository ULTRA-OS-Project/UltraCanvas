// OS/MSWindows/UltraCanvasWindowsDiagnostics.h
// Startup and crash diagnostics for Windows builds.
// Version: 1.3.1 - the crash dump no longer hangs when another thread is allocating (comment)
// Version: 1.3.0 - the crash reporter also reports abort(), std::terminate(), a corrupted heap
//                  and a stack overflow of the interface's thread
// Version: 1.2.1 - the dump folder's rule is UltraCanvasCrashDumpFolder() (comment)
// Version: 1.2.0 - ArmWindowsExitWatchdog / DisarmWindowsExitWatchdog
// Version: 1.1.0 - the crash report names functions from the COFF symbol table too
// Version: 1.0.0
// Author: UltraCanvas Framework
//
// Windows apps are linked with WIN32_EXECUTABLE (the GUI subsystem), which
// gives the process no console: `std::cerr` has nowhere to go, an unhandled
// exception kills the process without a word, and a failed initialisation used
// to return false and exit with no window and no message. On the developer's
// own machine that is invisible; on a user's machine it is the whole bug report
// ("it just doesn't start").
//
// The helpers here make that failure describable:
//
//   AttachParentConsole()          reconnects stdio to the console the process
//                                  was launched from, so running the EXE from
//                                  cmd/PowerShell shows its output.
//   ReleaseOwnConsole()            closes the empty console window Windows
//                                  opens for a console-subsystem app started
//                                  by a double-click.
//   LogWindowsStartupBanner()      records Windows build, architecture, paths
//                                  and locale — the first thing a "works on 10,
//                                  not on 11" report needs.
//   InstallWindowsCrashReporter()  turns a silent crash into a logged
//                                  exception code, address and faulting module,
//                                  a minidump the message box names, plus the
//                                  message box.
//   ReportWindowsStartupFailure()  reports a fatal init failure to the log and
//                                  to the user instead of exiting quietly.
//   ArmWindowsExitWatchdog()       ends a process whose main loop has ended but
//                                  which does not, and says where it stood.
//
// Every one of them but ReleaseOwnConsole() and ArmWindowsExitWatchdog() is
// diagnostic only: nothing else
// here changes what the app does when it starts successfully. Message boxes
// are suppressed by setting
// ULTRACANVAS_NO_ERROR_DIALOG=1, which is what a helper/child process
// (Ladybird's WebContent, a test runner, a CI job) should do so a failure logs
// and exits instead of blocking on a dialog nobody will click.
#pragma once

#ifndef ULTRACANVAS_WINDOWS_DIAGNOSTICS_H
#define ULTRACANVAS_WINDOWS_DIAGNOSTICS_H

#include <string>

namespace UltraCanvas {

    // Reconnects stdout/stderr/stdin to the console of the launching process,
    // when there is one and they are not already connected (a launcher that
    // redirects them to a file keeps its redirection). Returns true if the
    // process now has a console. A GUI process started from Explorer, or
    // detached with `start`, has no parent console and this returns false --
    // which is exactly why the log file matters more than the console.
    bool AttachParentConsole();

    // Lets go of the console when this process is the only one attached to
    // it - which is the case exactly when Windows opened it for this program,
    // i.e. a console-subsystem app (one kept so its command-line modes print
    // into the prompt, such as DeviceExplorer or UltraCleaner) started by a
    // double-click. Its empty window then closes as the GUI comes up. Started
    // from a prompt, the console is shared and kept. Nothing happens while
    // debugOutput is enabled (a Debug build, or ULTRACANVAS_DEBUG_LOG set),
    // because then the console is where the log goes. Returns true if the
    // console was released.
    bool ReleaseOwnConsole();

    // Windows version as reported by RtlGetVersion, e.g. "Windows 11 (10.0
    // build 22631)". GetVersionEx is deliberately not used: it reports 6.2 for
    // an application without a compatibility manifest, which would make every
    // Windows 10 and 11 machine look identical in a bug report.
    std::string GetWindowsVersionString();

    // Writes one block of environment facts to debugOutput: app name and
    // version-relevant paths, the Windows version above, process architecture,
    // whether the process is elevated, and the code page. Called once during
    // initialisation; harmless (and free) when the debug sink is off.
    void LogWindowsStartupBanner(const std::string& appName);

    // Installs an unhandled-exception filter, and beside it handlers for the
    // ends that never reach one: abort() (SIGABRT) and what ends in it -
    // std::terminate(), a failed assert(), a GLib fatal error - and a corrupted
    // heap (a vectored handler). An abort's report gives the text of the C++
    // exception nothing caught, when that was the reason. The calling thread
    // keeps 128 KB of stack back, so that a stack overflow on it can be
    // reported; call this on the thread the interface runs on. Calling it
    // again is fine. On a crash it writes a minidump
    // (every thread's stack, the module list, the memory the stacks refer to)
    // to %LOCALAPPDATA%\UltraCanvas\CrashDumps\<app>-<date>-<time>-<pid>.dmp,
    // appends one line to the ULTRACANVAS_DEBUG_LOG file naming the exception
    // code, the faulting address, the module that address belongs to, the
    // offset into it and the function (the nearest name in the module's export
    // table or, nearer, in the COFF symbol table of its file - which names an
    // application's .exe and code with internal linkage too), then - on x64 -
    // the call stack, one module+offset and function per caller, and shows a
    // message box with the same text, the memory the program and the system had
    // in use, and the dump's path. The log write goes straight to the file with the Win32 API -- no
    // allocation, no C++ stream, no lock -- because the process is already in
    // an undefined state and the normal sink may be mid-write; the dump writer
    // is resolved here, while the process is healthy, for the same reason.
    // ULTRACANVAS_CRASH_DUMP_DIR names another folder for the dump;
    // ULTRACANVAS_NO_CRASH_DUMP=1 writes none. The folder's rule is
    // UltraCanvasCrashDumpFolder() (UltraCanvasCrashDumpFolder.h), which a
    // tool reads to show the user where the dumps are.
    void InstallWindowsCrashReporter(const std::string& appName);

    // Arms the exit watchdog. Called by the Windows backend once the main
    // loop has ended. If the process is still running
    // ULTRACANVAS_EXIT_WATCHDOG_SECONDS later (10 by default; 0 arms none),
    // something in its shutdown waits for ever - a join, a lock - and it would
    // stay without a window, holding its files and its single-instance lock,
    // until ended in Task Manager. The watchdog then writes where the main
    // thread stood (on x64: its call stack, named as in a crash report) to the
    // ULTRACANVAS_DEBUG_LOG file and to <app>-exit-<date>-<time>-<pid>.txt
    // beside a minidump of every thread in the crash-dump folder, and ends the
    // process with exit code 124. Once ExitProcess has begun it can do
    // nothing: Windows kills every other thread first.
    void ArmWindowsExitWatchdog();
    // Lets an armed watchdog go: the application is initialised again.
    void DisarmWindowsExitWatchdog();

    // Logs `stage` + `detail` as a fatal startup failure and shows it in a
    // message box. Call before returning false from an initialisation step, so
    // the reason reaches the user rather than only the (possibly disabled) log.
    void ReportWindowsStartupFailure(const std::string& stage, const std::string& detail);

    // Reports a C++ exception that escaped an event handler on the UI thread
    // -- thrown somewhere below the window procedure, which runs inside a
    // callback the kernel dispatched. On x64 the unwinder cannot cross that
    // boundary, so without a catch at the window procedure the process dies
    // with STATUS_BAD_FUNCTION_TABLE (0xC00000FF) or the bare GCC throw code
    // (0x20474343) in the crash reporter, and the error text is lost. `where`
    // names the event, `what` is the exception text. Logged every time; shown
    // in a message box once per process, because the handler that threw is
    // usually hit again by the very next event of the same kind.
    void ReportWindowsEventException(const std::string& where, const std::string& what);

    // Formats a Win32 error code as "<code> (<FormatMessage text>)".
    std::string DescribeWin32Error(unsigned long error);

} // namespace UltraCanvas

#endif // ULTRACANVAS_WINDOWS_DIAGNOSTICS_H

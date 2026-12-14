// include/UltraCanvasElevatedFileOperations.h
// "Retry as administrator" for a file operation the current user is not
// allowed to perform - what Explorer offers when a delete answers "You need
// permission to perform this action": Windows asks for consent (the UAC
// prompt), and the operation runs again with administrator rights.
//
//   // At the very top of main(), before any UI:
//   int helperExit = 0;
//   if (ElevatedFileOperations::RunHelperIfRequested(argc, argv, helperExit))
//       return helperExit;
//
//   // Later, when a delete fails with a permission error:
//   if (ElevatedFileOperations::IsAvailable() &&
//       ElevatedFileOperations::IsPermissionFailure(ec)) {
//       auto result = ElevatedFileOperations::DeleteElevated({path});
//   }
//
// How it works: there is no way to raise the rights of a running process, so
// the retry starts a second copy of THIS executable with the shell's "runas"
// verb - Windows shows its consent prompt and, if the user agrees, starts the
// copy elevated. That copy sees the helper flag on its command line, does the
// deletion, writes what it could not delete into a report file the caller
// named, and exits without ever creating a window. RunHelperIfRequested is
// the host's half of that contract: the application calls it first thing in
// main(), so a copy started as the helper never gets as far as its UI. A host
// that never calls it never offers the retry either - IsAvailable() stays
// false - because relaunching an executable that would open a second main
// window instead of deleting anything helps nobody.
//
// What it does NOT do: change the user's rights for anything else (the
// elevated process lives for the one operation and exits), remember the
// consent (every retry asks again, as Explorer does), or delete anything the
// user did not name (the helper takes absolute paths only, and only the
// ones on its command line - nothing is read from a file it did not write).
//
// Backends: Windows (ShellExecuteEx "runas" + the process token's elevation
// state). Everywhere else IsAvailable() is false and DeleteElevated answers
// Unavailable, so callers keep the plain "Try again / Skip" choice there.
// Other modules' work runs through the same helper: a task registered under
// a flag of its own (RegisterHelperTask) is run by RunElevatedTask in the
// elevated copy, with a report file to write its answer into -
// UltraCanvasRemovableDrives looks for the programs holding a drive that way.
// Version: 1.3.0 - RegisterHelperTask / RunElevatedTask: another module's task
//                  run as administrator by the same helper
// Version: 1.2.0 - the helper removes through UltraCanvasFileRemoval (read-only
//                  folders, delete-pending entries) and names the file inside
//                  that refused; IsPermissionFailure says what it cannot tell
// Version: 1.1.0 - IsAvailable() false from an MSIX package without allowElevation
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework
#pragma once

#include <string>
#include <system_error>
#include <vector>

namespace UltraCanvas {
    namespace ElevatedFileOperations {

        // ===== RESULT =====
        enum class ElevatedOutcome {
            Completed,    // the helper ran; see `failures` for what it could not do
            Declined,     // the user answered No to the consent prompt (or it timed out)
            Failed,       // the helper could not be started at all - `error` says why
            Unavailable   // no backend, helper not wired, or already elevated
        };

        struct ElevatedFailure {
            std::string path;     // as handed in
            std::string reason;   // the system's wording, e.g. "The process cannot access the file …"
        };

        struct ElevatedDeleteResult {
            ElevatedOutcome outcome = ElevatedOutcome::Unavailable;
            std::string error;                      // Failed: why nothing ran
            std::vector<ElevatedFailure> failures;  // Completed: entries still there
        };

        // ===== HOST SIDE =====
        // Call first in main(). True: this process was started as the elevated
        // helper - the work is done, `exitCode` is the process result, return
        // it. False: an ordinary start, carry on. Calling this at all is what
        // tells IsAvailable() that a relaunch of this executable will behave;
        // on the platforms without a backend it records that and returns false.
        bool RunHelperIfRequested(int argc, char** argv, int& exitCode);

        // Whether a retry with administrator rights can be offered right now:
        // a backend exists, the host wired RunHelperIfRequested, this process
        // is not already elevated (when it is, the system has already said no
        // to an administrator, and asking again cannot change that), and it
        // may start an elevated process at all - a copy running from an MSIX
        // package may only when the package declares allowElevation.
        bool IsAvailable();

        // Whether this process already runs with administrator rights
        // (Windows: the token is elevated and runs at high integrity or
        // above - one restricted from an elevated token, at medium, is a
        // plain user's). False elsewhere.
        bool ProcessIsElevated();

        // Whether `ec`, from a failed std::filesystem operation, is the
        // permission refusal a retry as administrator may resolve - as
        // opposed to a sharing violation ("in use by another program"),
        // which no amount of rights gets past. It reads the code alone, and
        // on Windows a file mapped into a process (a running program, a
        // picture an image library holds) answers the same
        // ERROR_ACCESS_DENIED: RemoveFileSystemEntry / RemoveFileSystemTree
        // (UltraCanvasFileRemoval.h) tell those apart, and only their
        // FileRemovalProblem::NotPermitted is worth the retry.
        bool IsPermissionFailure(const std::error_code& ec);

        // Delete these entries (files, or folders with everything in them)
        // through the elevated helper. Absolute paths only. BLOCKS until the
        // consent prompt is answered and the helper has exited - run it off
        // the UI thread when the tree may be large. One consent prompt for
        // the whole list; a list too long for one command line asks once per
        // part. Read-only attributes inside are lifted the way the widget's
        // own delete lifts them, so a protected folder goes in one pass.
        ElevatedDeleteResult DeleteElevated(const std::vector<std::string>& paths);

        // ===== OTHER WORK AS ADMINISTRATOR =====
        // The helper runs another module's task as well: one registered under
        // a flag of its own runs in the elevated copy with a report file and
        // its arguments,
        //   <exe> <flag> <report file> <argument>...
        // writes its answer into the report and returns its exit code. Only
        // a registered flag is ever started elevated: an unknown one would
        // open the whole application, as administrator.
        using HelperTask = int (*)(const std::string& reportFile,
                                   const std::vector<std::string>& arguments);
        // Registers `task` under `flag` ("--uc-elevated-<what>"). It has to
        // be known to every copy of the program - the elevated one finds it
        // in RunHelperIfRequested, before main() does anything else - so a
        // module registers from a static initialiser. False when the flag is
        // malformed, taken by another task, or the delete helper's.
        bool RegisterHelperTask(const std::string& flag, HelperTask task);

        struct ElevatedTaskResult {
            ElevatedOutcome outcome = ElevatedOutcome::Unavailable;
            std::string error;    // Failed / Unavailable: why nothing ran
            int exitCode = -1;    // Completed: the task's exit code
            std::string report;   // Completed: what it wrote into the report file
        };
        // Runs the task registered under `flag` in an elevated copy of this
        // executable - one consent prompt - and hands back its report.
        // BLOCKS until the prompt is answered and the copy has exited: call
        // it from a worker thread. Unavailable where IsAvailable() is false;
        // Failed for a flag nobody registered, or arguments too long for
        // one command line.
        ElevatedTaskResult RunElevatedTask(const std::string& flag,
                                           const std::vector<std::string>& arguments);

        // ===== THE HELPER'S CONTRACT (exposed for the backend and the tests) =====
        // Command line of an elevated helper run:
        //   <exe> --uc-elevated-delete <report file> <absolute path>...
        // The helper deletes each path, writes one "<path>\t<reason>" line
        // per failure into the report file (UTF-8, LF), and exits 0 when
        // everything went, 1 when something is left, 2 when the arguments
        // made no sense.
        constexpr const char* kHelperDeleteFlag = "--uc-elevated-delete";
        constexpr int kHelperExitOk = 0;
        constexpr int kHelperExitPartial = 1;
        constexpr int kHelperExitBadArguments = 2;

        // The helper's work, platform-free: delete every path (absolute ones
        // only - a relative one is refused and reported), lifting read-only
        // bits first. Returns the exit code; `failures` names the rest.
        int RunHelperDelete(const std::vector<std::string>& paths,
                            std::vector<ElevatedFailure>& failures);

        // Report file encoding, both ways.
        std::string FormatReport(const std::vector<ElevatedFailure>& failures);
        std::vector<ElevatedFailure> ParseReport(const std::string& report);

        // One argument quoted for a Windows command line so CommandLineToArgvW
        // (and therefore the helper's argv) gets it back byte for byte:
        // quotes only when needed, backslashes before a quote doubled, the
        // quote itself escaped.
        std::string QuoteCommandLineArgument(const std::string& argument);

        // Split `paths` into runs whose quoted, space-joined length stays
        // under `maxLength` once `prefixLength` (the executable, the flag and
        // the report file, already quoted) is added. Every run holds at
        // least one path, however long, so nothing is silently dropped.
        std::vector<std::vector<std::string>> SplitIntoCommandLines(
                const std::vector<std::string>& paths,
                size_t prefixLength, size_t maxLength);

        // ===== BACKEND INTERFACE (implemented per platform under OS/<Platform>/) =====
        // Not part of the public surface. Windows implements them in
        // OS/MSWindows/UltraCanvasWindowsElevatedFileOperations.cpp; the core
        // file provides the no-backend fallbacks on every other platform.
        bool NativeProcessIsElevated();
        // Whether this process may start an elevated copy of itself at all.
        // False for a Windows program running from an MSIX package whose
        // manifest does not declare the restricted capability allowElevation:
        // Windows refuses it the elevation, so the retry is not offered.
        bool NativeCanStartElevatedCopy();
        bool NativeIsPermissionFailure(const std::error_code& ec);
        // This process's own command line as UTF-8 arguments, from the
        // system rather than from a narrow argv the C runtime may have
        // mangled. Empty when the platform has nothing better than argv.
        std::vector<std::string> NativeCommandLineArguments();
        // Start the helper for these paths and wait for it. False = no
        // backend; the result is untouched then.
        bool NativeRunElevatedDelete(const std::vector<std::string>& paths,
                                     ElevatedDeleteResult& out);
        // Start <exe> <flag> <report file> <arguments> elevated and wait for
        // it. False = no backend; the result is untouched then.
        bool NativeRunElevatedTask(const std::string& flag,
                                   const std::vector<std::string>& arguments,
                                   ElevatedTaskResult& out);

    } // namespace ElevatedFileOperations
} // namespace UltraCanvas

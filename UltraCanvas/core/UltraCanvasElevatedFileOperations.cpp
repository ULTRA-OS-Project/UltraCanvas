// core/UltraCanvasElevatedFileOperations.cpp
// Platform-independent half of the "retry as administrator" service: the
// host-side entry points, the helper's own work (a delete is a delete on
// every platform), the command-line and report encodings the two processes
// agree on, and the fallbacks for platforms without a backend. Every
// operating-system call lives in OS/<Platform>/.
// Version: 1.3.0 - RegisterHelperTask / RunElevatedTask: other modules' tasks in the helper
// Version: 1.2.0 - the helper removes through UltraCanvasFileRemoval: read-only
//                  folders lifted too, delete-pending entries a success, and
//                  a failure names the entry inside that refused and says
//                  when a program holds it
// Version: 1.1.0 - IsAvailable() asks NativeCanStartElevatedCopy (MSIX packages)
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework
#include "UltraCanvasElevatedFileOperations.h"
#include "UltraCanvasFileRemoval.h"   // RemoveFileSystemTree
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8

#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace UltraCanvas {
    namespace ElevatedFileOperations {

        namespace {
            // Set by RunHelperIfRequested: the host has wired the helper mode,
            // so relaunching this executable with the flag does the work
            // instead of opening a second main window.
            bool helperInstalled = false;

            // UTF-8 in, a path the platform opens correctly out. Local so this
            // file links on its own (the standalone test builds it without
            // UltraCanvasUtils).
            fs::path PathFromUtf8(const std::string& utf8) {
                return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));   // path-string-ok: char8_t is UTF-8 by definition
            }

            // The other modules' tasks, by flag. Filled from static
            // initialisers, so a function-local static: it exists before the
            // first of them runs, whatever order the files are initialised in.
            struct TaskTable {
                std::mutex mutex;
                std::map<std::string, HelperTask> tasks;
            };
            TaskTable& Tasks() {
                static TaskTable table;
                return table;
            }
            HelperTask FindTask(const std::string& flag) {
                TaskTable& table = Tasks();
                std::lock_guard<std::mutex> lock(table.mutex);
                auto it = table.tasks.find(flag);
                return it == table.tasks.end() ? nullptr : it->second;
            }
        }

        // ===== NO-BACKEND FALLBACKS =====
#if !defined(_WIN32) && !defined(_WIN64)
        bool NativeProcessIsElevated() { return false; }
        bool NativeCanStartElevatedCopy() { return false; }

        bool NativeIsPermissionFailure(const std::error_code& ec) {
            return ec == std::errc::permission_denied ||
                   ec == std::errc::operation_not_permitted;
        }

        std::vector<std::string> NativeCommandLineArguments() { return {}; }

        bool NativeRunElevatedDelete(const std::vector<std::string>&,
                                     ElevatedDeleteResult&) {
            return false;
        }

        bool NativeRunElevatedTask(const std::string&, const std::vector<std::string>&,
                                   ElevatedTaskResult&) {
            return false;
        }
#endif

        // ===== HOST SIDE =====
        bool RunHelperIfRequested(int argc, char** argv, int& exitCode) {
            helperInstalled = true;
            std::vector<std::string> args = NativeCommandLineArguments();
            if (args.empty()) {
                for (int i = 0; i < argc; ++i)
                    args.emplace_back(argv[i] ? argv[i] : "");
            }
            if (args.size() < 2) return false;
            if (args[1] != kHelperDeleteFlag) {
                // Another module's task, or an ordinary start.
                HelperTask task = FindTask(args[1]);
                if (!task) return false;
                if (args.size() < 3 || args[2].empty()) {
                    exitCode = kHelperExitBadArguments;
                    return true;
                }
                exitCode = task(args[2], std::vector<std::string>(args.begin() + 3, args.end()));
                return true;
            }

            // From here on this process IS the helper: whatever happens, the
            // caller returns exitCode instead of starting the application.
            if (args.size() < 3 || args[2].empty()) {
                exitCode = kHelperExitBadArguments;
                return true;
            }
            const std::vector<std::string> paths(args.begin() + 3, args.end());
            std::vector<ElevatedFailure> failures;
            exitCode = RunHelperDelete(paths, failures);

            // The report is the only channel back to the caller: an empty one
            // is written too, so the caller can tell "nothing failed" from
            // "the helper never got this far".
            std::ofstream report(PathFromUtf8(args[2]),
                                 std::ios::binary | std::ios::trunc);
            if (report) report << FormatReport(failures);
            else if (exitCode == kHelperExitOk) exitCode = kHelperExitPartial;
            return true;
        }

        bool ProcessIsElevated() { return NativeProcessIsElevated(); }

        bool IsAvailable() {
#if defined(_WIN32) || defined(_WIN64)
            return helperInstalled && !NativeProcessIsElevated() && NativeCanStartElevatedCopy();
#else
            return false;
#endif
        }

        bool IsPermissionFailure(const std::error_code& ec) {
            if (!ec) return false;
            return NativeIsPermissionFailure(ec);
        }

        ElevatedDeleteResult DeleteElevated(const std::vector<std::string>& paths) {
            ElevatedDeleteResult result;
            if (paths.empty()) {
                result.outcome = ElevatedOutcome::Completed;
                return result;
            }
            if (!IsAvailable()) {
                result.outcome = ElevatedOutcome::Unavailable;
                result.error = helperInstalled
                        ? "Retrying with administrator rights is not available here."
                        : "The application has not enabled retrying with "
                          "administrator rights.";
                return result;
            }
            if (!NativeRunElevatedDelete(paths, result)) {
                result.outcome = ElevatedOutcome::Unavailable;
                result.error = "Retrying with administrator rights is not "
                               "available on this platform.";
            }
            return result;
        }

        // ===== OTHER WORK AS ADMINISTRATOR =====
        bool RegisterHelperTask(const std::string& flag, HelperTask task) {
            if (!task || flag.rfind("--uc-elevated-", 0) != 0 || flag == kHelperDeleteFlag ||
                flag.find_first_of(" \t\"") != std::string::npos)
                return false;
            TaskTable& table = Tasks();
            std::lock_guard<std::mutex> lock(table.mutex);
            return table.tasks.emplace(flag, task).second;
        }

        ElevatedTaskResult RunElevatedTask(const std::string& flag,
                                           const std::vector<std::string>& arguments) {
            ElevatedTaskResult result;
            if (!FindTask(flag)) {
                // The elevated copy would not know it either, and would start
                // the whole application as administrator instead.
                result.outcome = ElevatedOutcome::Failed;
                result.error = "No task is registered for " + flag + ".";
                return result;
            }
            if (!IsAvailable()) {
                result.outcome = ElevatedOutcome::Unavailable;
                result.error = helperInstalled
                        ? "Running this as administrator is not available here."
                        : "The application has not enabled running work as administrator.";
                return result;
            }
            if (!NativeRunElevatedTask(flag, arguments, result)) {
                result.outcome = ElevatedOutcome::Unavailable;
                result.error = "Running this as administrator is not available on this platform.";
            }
            return result;
        }

        // ===== THE HELPER'S WORK =====
        int RunHelperDelete(const std::vector<std::string>& paths,
                            std::vector<ElevatedFailure>& failures) {
            if (paths.empty()) return kHelperExitBadArguments;
            for (const std::string& utf8 : paths) {
                const fs::path p = PathFromUtf8(utf8);
                // Only what the caller named in full: a relative path would
                // resolve against whatever the elevated process's working
                // directory happens to be.
                if (utf8.empty() || !p.is_absolute()) {
                    failures.push_back({utf8, "Not an absolute path"});
                    continue;
                }
                // Through UltraCanvasFileRemoval: read-only files and folders
                // are lifted as it goes, an entry already gone - or deleted
                // and only waiting for a program to let go - is a success.
                std::error_code ec;
                FileRemovalProblem problem = FileRemovalProblem::NoProblem;
                fs::path stoppedAt;
                if (RemoveFileSystemTree(p, ec, &problem, &stoppedAt)) continue;
                // The reason names the entry inside that refused, and says
                // so when a program holds it: that is the one thing an
                // administrator cannot get past, and the summary is where
                // the user learns it.
                std::string reason = ec.message();
                if (problem == FileRemovalProblem::InUse)
                    reason = "in use by a program (" + reason + ")";
                if (!stoppedAt.empty() && stoppedAt != p) {
                    const fs::path inside = stoppedAt.lexically_relative(p);
                    if (!inside.empty())
                        reason = PathToUtf8(inside) + ": " + reason;
                }
                failures.push_back({utf8, reason});
            }
            return failures.empty() ? kHelperExitOk : kHelperExitPartial;
        }

        // ===== REPORT ENCODING =====
        std::string FormatReport(const std::vector<ElevatedFailure>& failures) {
            std::string out;
            for (const ElevatedFailure& f : failures) {
                out += f.path;
                out += '\t';
                // A reason must stay on its line; Windows never puts a tab or
                // a newline in a path, and a reason from FormatMessage ends
                // in CR LF, which would otherwise split it.
                for (char c : f.reason) {
                    if (c == '\r') continue;
                    out += (c == '\n' || c == '\t') ? ' ' : c;
                }
                out += '\n';
            }
            return out;
        }

        std::vector<ElevatedFailure> ParseReport(const std::string& report) {
            std::vector<ElevatedFailure> out;
            size_t pos = 0;
            while (pos < report.size()) {
                size_t end = report.find('\n', pos);
                if (end == std::string::npos) end = report.size();
                std::string line = report.substr(pos, end - pos);
                pos = end + 1;
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty()) continue;
                const size_t tab = line.find('\t');
                ElevatedFailure f;
                f.path = line.substr(0, tab);
                if (tab != std::string::npos) f.reason = line.substr(tab + 1);
                out.push_back(std::move(f));
            }
            return out;
        }

        // ===== COMMAND LINE ENCODING =====
        std::string QuoteCommandLineArgument(const std::string& argument) {
            // The rules CommandLineToArgvW / the C runtime parse by: an
            // argument without spaces, tabs or quotes passes through
            // unchanged (a bare empty one would vanish, so it is quoted);
            // otherwise it is wrapped in quotes, every quote inside becomes
            // \", and the backslashes right before a quote (or the closing
            // one) are doubled so they stay backslashes.
            if (!argument.empty() &&
                argument.find_first_of(" \t\"") == std::string::npos)
                return argument;
            std::string out = "\"";
            size_t backslashes = 0;
            for (char c : argument) {
                if (c == '\\') { ++backslashes; continue; }
                if (c == '"') out.append(backslashes * 2 + 1, '\\');
                else          out.append(backslashes, '\\');
                backslashes = 0;
                out += c;
            }
            out.append(backslashes * 2, '\\');
            out += '"';
            return out;
        }

        std::vector<std::vector<std::string>> SplitIntoCommandLines(
                const std::vector<std::string>& paths,
                size_t prefixLength, size_t maxLength) {
            std::vector<std::vector<std::string>> runs;
            size_t length = prefixLength;
            for (const std::string& path : paths) {
                const size_t cost = QuoteCommandLineArgument(path).size() + 1;   // + separator
                if (!runs.empty() && !runs.back().empty() &&
                    length + cost > maxLength) {
                    runs.emplace_back();
                    length = prefixLength;
                }
                if (runs.empty()) runs.emplace_back();
                runs.back().push_back(path);
                length += cost;
            }
            return runs;
        }

    } // namespace ElevatedFileOperations
} // namespace UltraCanvas

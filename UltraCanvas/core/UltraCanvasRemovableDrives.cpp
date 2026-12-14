// core/UltraCanvasRemovableDrives.cpp
// The shared half of UltraCanvasRemovableDrives: the order of the list, the
// argument check, and the fallback backend for platforms with none. The
// platform halves are OS/Linux/UltraCanvasLinuxRemovableDrives.cpp,
// OS/MSWindows/UltraCanvasWindowsRemovableDrives.cpp and
// OS/MacOS/UltraCanvasMacOSRemovableDrives.mm.
// Version: 1.2.0 - ListDriveHolders, AdministratorWouldSeeMore, CloseHolder, ForceRemove: the mount points handed over
//                  in one spelling, holders sorted, this process never closed; canClose and
//                  canCloseAsAdministrator worked out here; ListDriveHoldersAsAdministrator,
//                  CloseHoldersAsAdministrator and the elevated helper's tasks (registered with
//                  ElevatedFileOperations)
// Version: 1.1.0 - the reasons a drive is not removed, and the labels beside it, go through Tr
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "UltraCanvasRemovableDrivesBackend.h"
#include "UltraCanvasElevatedFileOperations.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <set>

#ifdef _WIN32
#  include <process.h>   // _getpid
#else
#  include <unistd.h>    // getpid
#endif

namespace UltraCanvas {

std::string UltraCanvasRemovableDrives::GetBackendName() {
    return RemovableDrivesBackend::BackendName();
}

std::vector<RemovableDrive> UltraCanvasRemovableDrives::List(std::string* error) {
    std::string reason;
    std::vector<RemovableDrive> drives = RemovableDrivesBackend::List(reason);
    for (RemovableDrive& drive : drives) {
        if (drive.name.empty()) drive.name = !drive.labels.empty() && !drive.labels.front().empty()
                                                 ? drive.labels.front()
                                                 : Tr("Removable drive");
        drive.labels.resize(drive.mountPoints.size());
    }
    std::stable_sort(drives.begin(), drives.end(), [](const RemovableDrive& a, const RemovableDrive& b) {
        auto lower = [](std::string text) {
            std::transform(text.begin(), text.end(), text.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return text;
        };
        return lower(a.name) < lower(b.name);
    });
    if (error) *error = reason;
    return drives;
}

bool UltraCanvasRemovableDrives::SafelyRemove(const std::string& id, std::string* error) {
    if (id.empty()) {
        if (error) *error = "No drive was named.";
        return false;
    }
    std::string reason;
    if (RemovableDrivesBackend::SafelyRemove(id, reason)) return true;
    if (error) *error = reason.empty() ? Tr("The drive could not be removed safely.") : reason;
    return false;
}

namespace {
    // One spelling for the backends: no trailing separator ("E:", not "E:\\"),
    // except the root itself.
    std::vector<std::string> NormalizedMountPoints(const std::vector<std::string>& mountPoints) {
        std::vector<std::string> points;
        for (std::string point : mountPoints) {
            while (point.size() > 1 && (point.back() == '/' || point.back() == '\\')) point.pop_back();
            if (!point.empty()) points.push_back(point);
        }
        return points;
    }

    int64_t ThisProcessId() {
#ifdef _WIN32
        return static_cast<int64_t>(::_getpid());
#else
        return static_cast<int64_t>(::getpid());
#endif
    }

    // What this process may do about each holder, and the order the person
    // reads them in: by name, this process last.
    void FinishHolders(std::vector<DriveHolder>& holders) {
        const int64_t self = ThisProcessId();
        for (DriveHolder& holder : holders) {
            if (holder.pid == self) holder.isThisProcess = true;
            holder.canClose = !holder.isThisProcess && !holder.isSystemShell && !holder.isService &&
                              RemovableDrivesBackend::CanCloseHolder(holder.pid);
            // What only an elevated copy may close - it has to be able to start.
            holder.canCloseAsAdministrator = !holder.canClose && !holder.isThisProcess &&
                                             !holder.isSystemShell && !holder.isService &&
                                             ElevatedFileOperations::IsAvailable() &&
                                             RemovableDrivesBackend::CanCloseHolderAsAdministrator(holder.pid);
        }
        std::stable_sort(holders.begin(), holders.end(), [](const DriveHolder& a, const DriveHolder& b) {
            if (a.isThisProcess != b.isThisProcess) return b.isThisProcess;   // this process last
            auto lower = [](std::string text) {
                std::transform(text.begin(), text.end(), text.begin(),
                               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                return text;
            };
            const std::string la = lower(a.name), lb = lower(b.name);
            return la != lb ? la < lb : a.pid < b.pid;
        });
    }

    // The elevated copy's half of ListDriveHoldersAsAdministrator: the list,
    // without the copy itself, into the report. 0 = listed, 1 = the scan
    // or the report failed (an "E" line says why when it could be written),
    // 2 = no mount point.
    int RunHoldersHelperTask(const std::string& reportFile, const std::vector<std::string>& mountPoints) {
        if (mountPoints.empty()) return ElevatedFileOperations::kHelperExitBadArguments;
        std::string error;
        std::vector<DriveHolder> holders = UltraCanvasRemovableDrives::ListDriveHolders(mountPoints, &error);
        holders.erase(std::remove_if(holders.begin(), holders.end(),
                                     [](const DriveHolder& h) { return h.isThisProcess; }),
                      holders.end());
        std::ofstream report(PathFromUtf8(reportFile), std::ios::binary | std::ios::trunc);
        if (!report) return ElevatedFileOperations::kHelperExitPartial;
        report << RemovableDrivesBackend::FormatHoldersReport(holders, error);
        report.close();
        return report && error.empty() ? ElevatedFileOperations::kHelperExitOk
                                       : ElevatedFileOperations::kHelperExitPartial;
    }

    // The pids of "<pid>,<pid>...": empty when one of them is not a pid.
    std::vector<int64_t> ParsePidList(const std::string& text) {
        std::vector<int64_t> pids;
        size_t from = 0;
        while (from <= text.size()) {
            size_t comma = text.find(',', from);
            if (comma == std::string::npos) comma = text.size();
            const std::string field = text.substr(from, comma - from);
            char* end = nullptr;
            const long long pid = std::strtoll(field.c_str(), &end, 10);
            if (field.empty() || pid <= 0 || !end || *end != '\0') return {};
            pids.push_back(pid);
            from = comma + 1;
        }
        return pids;
    }

    // The elevated copy's half of CloseHoldersAsAdministrator. It closes a
    // pid only when it still holds the drive - in its own, elevated, list -
    // and that list says it may be closed: a pid that went meanwhile, or now
    // belongs to another program, is left alone, and so is a service, the
    // desktop's file manager and anything Windows cannot run without. Then
    // it looks again. 0 = all closed and the list written, 1 = something
    // was not closed or the second look failed, 2 = the arguments made no
    // sense.
    int RunCloseHoldersHelperTask(const std::string& reportFile, const std::vector<std::string>& arguments) {
        if (arguments.size() < 3 || (arguments[0] != "close" && arguments[0] != "end"))
            return ElevatedFileOperations::kHelperExitBadArguments;
        const bool force = arguments[0] == "end";
        const std::vector<int64_t> pids = ParsePidList(arguments[1]);
        if (pids.empty()) return ElevatedFileOperations::kHelperExitBadArguments;
        const std::vector<std::string> mountPoints(arguments.begin() + 2, arguments.end());

        std::vector<DriveHolderNotClosed> notClosed;
        const std::vector<DriveHolder> before = UltraCanvasRemovableDrives::ListDriveHolders(mountPoints);
        std::set<int64_t> done;
        for (int64_t pid : pids) {
            if (!done.insert(pid).second) continue;
            const auto holder = std::find_if(before.begin(), before.end(),
                                             [pid](const DriveHolder& h) { return h.pid == pid; });
            if (holder == before.end()) continue;   // not on the drive (any more): nothing to close
            if (!holder->canClose) {
                notClosed.push_back({pid, holder->isService
                                                  ? Tr("A system service is not closed.")
                                                  : Tr("The program could not be closed.")});
                continue;
            }
            std::string why;
            if (!UltraCanvasRemovableDrives::CloseHolder(pid, force, &why)) notClosed.push_back({pid, why});
        }

        std::string error;
        std::vector<DriveHolder> after = UltraCanvasRemovableDrives::ListDriveHolders(mountPoints, &error);
        after.erase(std::remove_if(after.begin(), after.end(), [](const DriveHolder& h) { return h.isThisProcess; }),
                    after.end());
        std::ofstream report(PathFromUtf8(reportFile), std::ios::binary | std::ios::trunc);
        if (!report) return ElevatedFileOperations::kHelperExitPartial;
        report << RemovableDrivesBackend::FormatHoldersReport(after, error)
               << RemovableDrivesBackend::FormatNotClosedReport(notClosed);
        report.close();
        return report && error.empty() && notClosed.empty() ? ElevatedFileOperations::kHelperExitOk
                                                            : ElevatedFileOperations::kHelperExitPartial;
    }

    // Known to every copy of the program before main(), the elevated one
    // included, which finds them in ElevatedFileOperations::RunHelperIfRequested.
    [[maybe_unused]] const bool holdersTaskRegistered = ElevatedFileOperations::RegisterHelperTask(
            RemovableDrivesBackend::kHoldersHelperFlag, &RunHoldersHelperTask);
    [[maybe_unused]] const bool closeHoldersTaskRegistered = ElevatedFileOperations::RegisterHelperTask(
            RemovableDrivesBackend::kCloseHoldersHelperFlag, &RunCloseHoldersHelperTask);
} // namespace

std::vector<DriveHolder> UltraCanvasRemovableDrives::ListDriveHolders(
        const std::vector<std::string>& mountPoints, std::string* error) {
    const std::vector<std::string> points = NormalizedMountPoints(mountPoints);
    std::string reason;
    std::vector<DriveHolder> holders;
    if (!points.empty()) holders = RemovableDrivesBackend::ListHolders(points, reason);
    FinishHolders(holders);
    if (error) *error = reason;
    return holders;
}

bool UltraCanvasRemovableDrives::CanLookAsAdministrator() {
    return RemovableDrivesBackend::AdministratorWouldSeeMore() && ElevatedFileOperations::IsAvailable();
}

bool UltraCanvasRemovableDrives::ListDriveHoldersAsAdministrator(const std::vector<std::string>& mountPoints,
                                                                 std::vector<DriveHolder>& holders,
                                                                 bool* declined, std::string* error) {
    holders.clear();
    if (declined) *declined = false;
    const std::vector<std::string> points = NormalizedMountPoints(mountPoints);
    auto fail = [error](const std::string& detail) {
        if (error) {
            *error = Tr("The programs using the drive could not be looked up.");
            if (!detail.empty()) *error += " " + detail;
        }
        return false;
    };
    if (points.empty()) return fail("");
    const ElevatedFileOperations::ElevatedTaskResult result =
            ElevatedFileOperations::RunElevatedTask(RemovableDrivesBackend::kHoldersHelperFlag, points);
    if (result.outcome == ElevatedFileOperations::ElevatedOutcome::Declined) {
        if (declined) *declined = true;
        return false;
    }
    if (result.outcome != ElevatedFileOperations::ElevatedOutcome::Completed) return fail(result.error);
    std::string scanError;
    std::vector<DriveHolder> found = RemovableDrivesBackend::ParseHoldersReport(result.report, scanError);
    // Nothing written and no success: the copy stopped before it could say.
    if (result.exitCode != ElevatedFileOperations::kHelperExitOk && found.empty())
        return fail(scanError);
    FinishHolders(found);
    holders = std::move(found);
    return true;
}

bool UltraCanvasRemovableDrives::CloseHoldersAsAdministrator(const std::vector<std::string>& mountPoints,
                                                             const std::vector<int64_t>& pids, bool force,
                                                             std::vector<DriveHolderNotClosed>* notClosed,
                                                             std::vector<DriveHolder>* holdersAfter,
                                                             bool* declined, std::string* error) {
    if (notClosed) notClosed->clear();
    if (holdersAfter) holdersAfter->clear();
    if (declined) *declined = false;
    auto fail = [error](const std::string& detail) {
        if (error) {
            *error = Tr("The programs could not be closed as administrator.");
            if (!detail.empty()) *error += " " + detail;
        }
        return false;
    };
    const std::vector<std::string> points = NormalizedMountPoints(mountPoints);
    std::string pidList;
    for (int64_t pid : pids) {
        if (pid <= 0 || pid == ThisProcessId()) continue;   // never this process
        if (!pidList.empty()) pidList += ',';
        pidList += std::to_string(pid);
    }
    if (points.empty() || pidList.empty()) return fail("");
    std::vector<std::string> arguments{force ? "end" : "close", pidList};
    arguments.insert(arguments.end(), points.begin(), points.end());
    const ElevatedFileOperations::ElevatedTaskResult result =
            ElevatedFileOperations::RunElevatedTask(RemovableDrivesBackend::kCloseHoldersHelperFlag, arguments);
    if (result.outcome == ElevatedFileOperations::ElevatedOutcome::Declined) {
        if (declined) *declined = true;
        return false;
    }
    if (result.outcome != ElevatedFileOperations::ElevatedOutcome::Completed) return fail(result.error);
    // Bad arguments, or nothing written: the copy stopped before it could say.
    if (result.exitCode == ElevatedFileOperations::kHelperExitBadArguments ||
        (result.exitCode != ElevatedFileOperations::kHelperExitOk && result.report.empty()))
        return fail("");
    std::string scanError;
    std::vector<DriveHolder> after = RemovableDrivesBackend::ParseHoldersReport(result.report, scanError);
    FinishHolders(after);
    if (holdersAfter) *holdersAfter = std::move(after);
    if (notClosed) *notClosed = RemovableDrivesBackend::ParseNotClosedReport(result.report);
    return true;
}

bool UltraCanvasRemovableDrives::AdministratorWouldSeeMore() {
    return RemovableDrivesBackend::AdministratorWouldSeeMore();
}

bool UltraCanvasRemovableDrives::CloseHolder(int64_t pid, bool force, std::string* error, int waitMs) {
    if (pid <= 0) {
        if (error) *error = "No program was named.";
        return false;
    }
    std::string reason;
    if (RemovableDrivesBackend::CloseHolder(pid, force, waitMs < 0 ? 0 : waitMs, reason)) return true;
    if (error) *error = reason.empty() ? Tr("The program could not be closed.") : reason;
    return false;
}

int UltraCanvasRemovableDrives::CloseFileManagerWindows(const std::vector<std::string>& mountPoints) {
    const std::vector<std::string> points = NormalizedMountPoints(mountPoints);
    return points.empty() ? 0 : RemovableDrivesBackend::CloseFileManagerWindows(points);
}

bool UltraCanvasRemovableDrives::CanForceRemove() {
    return RemovableDrivesBackend::CanForceRemove();
}

bool UltraCanvasRemovableDrives::ForceRemove(const std::string& id, std::string* error) {
    if (id.empty()) {
        if (error) *error = "No drive was named.";
        return false;
    }
    std::string reason;
    if (RemovableDrivesBackend::ForceRemove(id, reason)) return true;
    if (error) *error = reason.empty() ? Tr("The drive could not be removed.") : reason;
    return false;
}

// ===== THE ELEVATED HELPER'S REPORT =====

namespace RemovableDrivesBackend {
    namespace {
        std::string ReportField(std::string text) {
            for (char& c : text)
                if (c == '\t' || c == '\n' || c == '\r') c = ' ';
            return text;
        }
    } // namespace

    std::string FormatHoldersReport(const std::vector<DriveHolder>& holders, const std::string& error) {
        std::string out;
        for (const DriveHolder& holder : holders) {
            std::string marks;
            if (holder.workingFolder) marks += 'w';
            if (holder.runsFromDrive) marks += 'r';
            if (holder.isSystemShell) marks += 's';
            if (holder.isService) marks += 'v';
            out += "H\t" + std::to_string(holder.pid) + "\t" + marks + "\t" + ReportField(holder.name) + "\t" +
                   ReportField(holder.program) + "\n";
            for (const std::string& file : holder.files) out += "F\t" + ReportField(file) + "\n";
        }
        if (!error.empty()) out += "E\t" + ReportField(error) + "\n";
        return out;
    }

    std::string FormatNotClosedReport(const std::vector<DriveHolderNotClosed>& notClosed) {
        std::string out;
        for (const DriveHolderNotClosed& entry : notClosed)
            out += "X\t" + std::to_string(entry.pid) + "\t" + ReportField(entry.reason) + "\n";
        return out;
    }

    std::vector<DriveHolderNotClosed> ParseNotClosedReport(const std::string& report) {
        std::vector<DriveHolderNotClosed> notClosed;
        size_t start = 0;
        while (start < report.size()) {
            size_t end = report.find('\n', start);
            if (end == std::string::npos) end = report.size();
            std::string line = report.substr(start, end - start);
            start = end + 1;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.size() < 2 || line[0] != 'X' || line[1] != '\t') continue;
            const size_t tab = line.find('\t', 2);
            const std::string pidText = line.substr(2, tab == std::string::npos ? std::string::npos : tab - 2);
            char* endOfPid = nullptr;
            const long long pid = std::strtoll(pidText.c_str(), &endOfPid, 10);
            if (pid <= 0 || !endOfPid || *endOfPid != '\0') continue;
            notClosed.push_back({pid, tab == std::string::npos ? std::string() : line.substr(tab + 1)});
        }
        return notClosed;
    }

    std::vector<DriveHolder> ParseHoldersReport(const std::string& report, std::string& error) {
        std::vector<DriveHolder> holders;
        bool inHolder = false;   // F lines belong to the H line above, when it was read
        size_t start = 0;
        while (start < report.size()) {
            size_t end = report.find('\n', start);
            if (end == std::string::npos) end = report.size();
            std::string line = report.substr(start, end - start);
            start = end + 1;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.size() < 2 || line[1] != '\t') continue;
            const std::string rest = line.substr(2);
            if (line[0] == 'E') {
                error = rest;
            } else if (line[0] == 'F') {
                if (inHolder) holders.back().files.push_back(rest);
            } else if (line[0] == 'H') {
                inHolder = false;
                std::vector<std::string> fields;
                size_t from = 0;
                for (int i = 0; i < 3; ++i) {
                    const size_t tab = rest.find('\t', from);
                    if (tab == std::string::npos) break;
                    fields.push_back(rest.substr(from, tab - from));
                    from = tab + 1;
                }
                if (fields.size() != 3) continue;
                fields.push_back(rest.substr(from));
                char* endOfPid = nullptr;
                const long long pid = std::strtoll(fields[0].c_str(), &endOfPid, 10);
                if (pid <= 0 || !endOfPid || *endOfPid != '\0') continue;
                DriveHolder holder;
                holder.pid = pid;
                holder.workingFolder = fields[1].find('w') != std::string::npos;
                holder.runsFromDrive = fields[1].find('r') != std::string::npos;
                holder.isSystemShell = fields[1].find('s') != std::string::npos;
                holder.isService = fields[1].find('v') != std::string::npos;
                holder.name = fields[2];
                holder.program = fields[3];
                holders.push_back(std::move(holder));
                inHolder = true;
            }
        }
        return holders;
    }
} // namespace RemovableDrivesBackend

// ===== FALLBACK BACKEND =====

#ifndef ULTRACANVAS_REMOVABLEDRIVES_NATIVE
namespace RemovableDrivesBackend {
    std::string BackendName() { return "null"; }
    std::vector<RemovableDrive> List(std::string& error) {
        error = Tr("Removable drives are not listed on this platform yet.");
        return {};
    }
    bool SafelyRemove(const std::string&, std::string& error) {
        error = Tr("Removable drives are not removed on this platform yet.");
        return false;
    }
    std::vector<DriveHolder> ListHolders(const std::vector<std::string>&, std::string& error) {
        error = Tr("The programs using the drive could not be looked up.");
        return {};
    }
    bool AdministratorWouldSeeMore() { return false; }
    bool CanCloseHolder(int64_t) { return false; }
    bool CanCloseHolderAsAdministrator(int64_t) { return false; }
    bool CloseHolder(int64_t, bool, int, std::string& error) {
        error = Tr("The program could not be closed.");
        return false;
    }
    int CloseFileManagerWindows(const std::vector<std::string>&) { return 0; }
    bool CanForceRemove() { return false; }
    bool ForceRemove(const std::string&, std::string& error) {
        error = Tr("Removable drives are not removed on this platform yet.");
        return false;
    }
} // namespace RemovableDrivesBackend
#endif

} // namespace UltraCanvas

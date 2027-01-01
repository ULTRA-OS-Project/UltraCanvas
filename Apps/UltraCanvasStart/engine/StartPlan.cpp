// Apps/UltraCanvasStart/engine/StartPlan.cpp
// Version: 0.1.9 - the report warns where the SDK is not for this system
// Version: 0.1.8 - the SDK step names the archive's address and the Download button
// Version: 0.1.7 - an installed MSYS2 is updated before pacman installs
// Version: 0.1.6 - Windows without MSYS2: winget sets it up before pacman installs
// Version: 0.1.5 - a check switched off on the Tools step is not installed
// Version: 0.1.4 - the SDK step names the download page and the Unpack button
// Version: 0.1.3 - the steps, not the pages, in the plan's wording
// Version: 0.1.2 - the plan and the report name the chosen assistant
// Version: 0.1.1 - notes are one action each, in Markdown; the report prints them plain
// Author: UltraCanvas Framework / ULTRA OS
#include "StartPlan.h"

#include "StartGuide.h"
#include "StartPackages.h"
#include "StartProject.h"
#include "StartSdk.h"
#include "StartSystem.h"

#include <algorithm>
#include <map>

namespace UltraCanvasStart {

namespace {

PackageManager DefaultManagerFor(Platform platform) {
    switch (platform) {
        case Platform::Linux:   return PackageManager::Apt;
        case Platform::MacOS:   return PackageManager::Homebrew;
        case Platform::Windows: return PackageManager::Msys2Pacman;
        default:                return PackageManager::NoPackageManager;
    }
}

} // namespace

std::vector<std::string> PlatformNotes(const SystemProfile& profile, Platform target) {
    // One action or one fact per note, in Markdown: commands in backticks,
    // addresses bare (the pages link them, the report prints them plain).
    std::vector<std::string> notes;
    const bool local = target == profile.platform;
    switch (target) {
        case Platform::MacOS:
            notes.push_back("Install the Xcode command line tools first: `xcode-select --install`");
            if (!local || profile.packageManagerPath.empty()) {
                notes.push_back("Homebrew installs the libraries: one command in Terminal from https://brew.sh");
            }
            notes.push_back("Build with `cmake -G Xcode` or the default generator");
            notes.push_back("Package with `package-macos.sh`");
            break;
        case Platform::Windows:
            notes.push_back("The build runs inside MSYS2, in the **CLANG64** shell (**CLANGARM64** on an ARM machine), not in Visual Studio");
            if (local && profile.msysPrefix.empty()) {
                notes.push_back("MSYS2 was not found: the Tools step's Install sets it up with `winget install MSYS2.MSYS2`, "
                                "or install it yourself from https://www.msys2.org to `C:\\msys64`");
            }
            notes.push_back("`build-win.cmd` at the repository root configures and builds");
            notes.push_back("`package-win.sh` makes the standalone zip");
            break;
        case Platform::Linux:
            if (local && profile.packageManager == PackageManager::NoPackageManager) {
                notes.push_back("No apt, dnf, pacman or zypper was found: install the packages named below with your distribution's tool");
            }
            notes.push_back("A C++20 compiler: `clang` 14 or newer, or `gcc` 11 or newer (CI builds with clang)");
            break;
        default:
            break;
    }
    return notes;
}

Plan BuildPlan(const SystemProfile& profile, const Choices& choices,
               const std::vector<CheckResult>& checks) {
    Plan plan;
    plan.profile = profile;
    plan.choices = choices;
    plan.checks = checks;

    const Platform target = choices.platform == Platform::Unknown ? profile.platform
                                                                  : choices.platform;
    const bool local = target == profile.platform;
    PackageManager manager = local ? profile.packageManager : DefaultManagerFor(target);
    if (local && manager == PackageManager::NoPackageManager) manager = DefaultManagerFor(target);

    plan.notes = PlatformNotes(profile, target);

    // ---- packages -----------------------------------------------------------
    std::vector<std::string> packages;
    if (local && !checks.empty()) {
        // Only what the checks say is missing, plus the ones that cannot be
        // checked (the manager skips installed ones anyway).
        for (const auto& check : checks) {
            if (check.packageName.empty() || choices.Skips(check.dependencyId)) continue;
            const bool wanted = !check.checked || !check.present || !check.versionOk;
            if (wanted && std::find(packages.begin(), packages.end(), check.packageName) == packages.end()) {
                packages.push_back(check.packageName);
            }
        }
    } else {
        packages = PackageNames(DependenciesFor(choices, manager), manager);
        if (manager == PackageManager::Msys2Pacman) {
            const std::string arch = local ? profile.architecture : "x86_64";
            for (auto& p : packages) p = Msys2PackageForArchitecture(p, arch);
        }
    }
    // Windows without MSYS2: set it up first, then its pacman at the place
    // winget puts it.
    const bool setUpMsys2 = local && target == Platform::Windows && profile.msysPrefix.empty() && !packages.empty();
    if (setUpMsys2) {
        for (auto& step : Msys2SetupSteps(kMsys2DefaultRoot)) plan.steps.push_back(std::move(step));
    } else if (local && target == Platform::Windows && !packages.empty()) {
        for (auto& step : Msys2UpdateSteps(profile.msysPrefix)) plan.steps.push_back(std::move(step));
    }
    if (!packages.empty()) {
        std::string program;
        if (local) program = profile.packageManagerPath;
        if (setUpMsys2) program = std::string(kMsys2DefaultRoot) + "/usr/bin/pacman.exe";
        PlanStep install = InstallStep(manager, packages, program);
        if (manager == PackageManager::Msys2Pacman) {
            install.description += " (run in the MSYS2 CLANG64 shell)";
        }
        plan.steps.push_back(install);
    }

    // ---- the framework ------------------------------------------------------
    const std::string version = FrameworkVersion();
    const std::string arch = local ? profile.architecture : "x86_64";
    if (choices.useSdk) {
        PlanStep download;
        download.kind = StepKind::Download;
        download.title = "Get the UltraCanvas SDK " + SdkArtifactName(target, version, arch);
        download.description = "The framework prebuilt for " + PlatformName(target) + " " + arch +
                               ": the Framework step's Download button fetches " +
                               SdkDownloadUrl(target, version, arch) + ", checks it against the " +
                               "version's SHA256SUMS and unpacks it (also on " +
                               SdkReleasePage(version) + ")";
        plan.steps.push_back(download);
    }
    if (choices.cloneFramework || !choices.useSdk) {
        std::string destination = choices.projectFolder.empty() ? "UltraCanvas"
                                                                : choices.projectFolder + "/../UltraCanvas";
        plan.steps.push_back(CloneStep(destination));
    }

    // ---- the project --------------------------------------------------------
    {
        PlanStep scaffold;
        scaffold.kind = StepKind::Scaffold;
        scaffold.title = "Create the " + IdentifierFrom(choices.appName) + " project";
        scaffold.description = "CMakeLists.txt, main.cpp, CMakePresets.json, README.md" +
                               std::string(choices.useAi ? " and " + AssistantInstructionFile(choices.assistant) : "") + " in " +
                               (choices.projectFolder.empty() ? std::string("the chosen folder")
                                                              : choices.projectFolder);
        plan.steps.push_back(scaffold);
    }

    // ---- the assistant ------------------------------------------------------
    if (choices.useAi) {
        PlanStep ai;
        ai.kind = StepKind::Manual;
        const std::string name = AssistantName(choices.assistant);
        ai.title = choices.cloudOnly ? "Connect " + name + " to the repository on GitHub"
                                     : (choices.assistant == Assistant::Other
                                            ? "Point the assistant at the project"
                                            : "Install " + name + " and open the project with it");
        ai.description = choices.cloudOnly
            ? "No compiler here: GitHub Actions builds. Follow Docs/GettingStarted-Cloud.md; "
              "the Features step has the checklist."
            : "The Features step has the install command; the Done page has the first prompt to give it.";
        plan.steps.push_back(ai);
    }
    return plan;
}

std::string DisplayCommand(const std::vector<std::string>& argv, bool elevated) {
    std::string line = elevated ? "sudo " : "";
    for (size_t i = 0; i < argv.size(); ++i) {
        if (i) line += ' ';
        const bool quote = argv[i].find(' ') != std::string::npos;
        if (quote) line += '"';
        line += argv[i];
        if (quote) line += '"';
    }
    return line;
}

std::string RenderReport(const Plan& plan) {
    const auto& p = plan.profile;
    std::string out;
    out += "UltraCanvasStart report\n";
    out += "=======================\n\n";
    out += "System\n";
    out += "  Platform:         " + PlatformName(p.platform) + "\n";
    out += "  OS:               " + p.osName + (p.osVersion.empty() ? "" : " " + p.osVersion) + "\n";
    out += "  Architecture:     " + p.architecture + "\n";
    if (!p.distributionId.empty()) out += "  Distribution:     " + p.distributionId + "\n";
    out += "  Package manager:  " + PackageManagerName(p.packageManager) +
           (p.packageManagerPath.empty() ? "" : " (" + p.packageManagerPath + ")") + "\n";
    if (!p.msysPrefix.empty()) out += "  MSYS2:            " + p.msysPrefix + "\n";
    const Platform target = plan.choices.platform == Platform::Unknown ? p.platform : plan.choices.platform;
    out += "  Instructions for: " + PlatformName(target) + "\n\n";

    out += "Choices\n";
    out += "  Features: ";
    for (size_t i = 0; i < plan.choices.groups.size(); ++i) {
        if (i) out += ", ";
        out += DependencyGroupTitle(plan.choices.groups[i]);
    }
    out += "\n";
    out += std::string("  Framework: ") + (plan.choices.useSdk ? "prebuilt SDK" : "built from source") +
           (plan.choices.cloneFramework ? ", repository cloned" : "") + "\n";
    // Under the choice, so that --check says it too, which stops before the plan.
    if (plan.choices.useSdk && target == p.platform && !SdkFitsSystem(p)) {
        out += "  Warning: " + SdkSystemWarning(p) + "\n";
    }
    out += std::string("  AI assistant: ") + (plan.choices.useAi
               ? AssistantName(plan.choices.assistant) + (plan.choices.cloudOnly ? " via GitHub, no local compiler" : " locally")
               : "no") + "\n";
    out += "  Application: " + plan.choices.appName +
           (plan.choices.projectFolder.empty() ? "" : " in " + plan.choices.projectFolder) + "\n\n";

    if (!plan.checks.empty()) {
        out += "Checks (" + std::to_string(plan.MissingCount()) + " missing)\n";
        std::map<DependencyGroup, std::vector<const CheckResult*>> byGroup;
        for (const auto& c : plan.checks) byGroup[c.group].push_back(&c);
        for (const auto& [group, list] : byGroup) {
            out += "  " + DependencyGroupTitle(group) + "\n";
            for (const auto* c : list) {
                const char* mark = !c->checked ? "?" : (c->present && c->versionOk ? "+" : "-");
                std::string line = std::string("    [") + mark + "] " + c->title;
                if (!c->version.empty()) line += "  " + c->version;
                if (!c->present || !c->versionOk || !c->checked) line += "  (" + c->detail + ")";
                if (!c->packageName.empty() && (!c->present || !c->versionOk || !c->checked)) {
                    line += plan.choices.Skips(c->dependencyId) ? "  (switched off, not installed)"
                                                                : "  -> " + c->packageName;
                }
                out += line + "\n";
            }
        }
        out += "\n";
    }

    out += "Plan\n";
    int n = 0;
    for (const auto& step : plan.steps) {
        out += "  " + std::to_string(++n) + ". " + step.title + (step.done ? "  [done]" : "") + "\n";
        out += "     " + step.description + "\n";
        if (!step.argv.empty()) out += "     $ " + DisplayCommand(step.argv, step.needsElevation) + "\n";
    }
    if (!plan.notes.empty()) {
        out += "\nNotes\n";
        for (const auto& note : plan.notes) out += "  * " + PlainText(note) + "\n";
    }
    return out;
}

} // namespace UltraCanvasStart

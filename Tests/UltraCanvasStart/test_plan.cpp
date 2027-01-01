// Tests/UltraCanvasStart/test_plan.cpp
// The plan, the SDK names and the report.
// Version: 0.1.9 - a server that does not answer is asked again, and said so
// Version: 0.1.8 - which systems the prebuilt SDK is for, and the warning on the others
// Version: 0.1.7 - the update from a server: the newest version with this machine's archive
// Version: 0.1.6 - pub/LATEST: ParseLatestVersion, CheckSdkUpdate's failures,
//                  the matching UltraCanvasStart's name
// Version: 0.1.5 - the SDK's address on start.ultraos.eu, ChecksumFor, DownloadSdk's failures
// Version: 0.1.4 - an installed MSYS2 is updated first; RunStep streams its lines
// Version: 0.1.3 - Windows without MSYS2: winget sets it up before pacman
// Version: 0.1.2 - a check switched off is left out of the install
// Version: 0.1.1 - the SDK download page and SdkUnpackedFolder
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include "StartPlan.h"

#include <algorithm>
#include <filesystem>
#include "StartGuide.h"
#include "StartRunner.h"
#include "StartSdk.h"
#include "StartSystem.h"
#include "UltraCanvasPathUtf8.h"
#if defined(ULTRACANVAS_HAS_NET) && ULTRACANVAS_HAS_NET
#include "../UltraSocial/fake_http_server.h"
#include "UltraNet/UltraNetCore.h"
#endif

using namespace UltraCanvasStart;

namespace {
SystemProfile UbuntuProfile() {
    SystemProfile p;
    p.platform = Platform::Linux;
    p.osName = "Ubuntu 24.04 LTS";
    p.architecture = "x86_64";
    p.distributionId = "ubuntu";
    p.packageManager = PackageManager::Apt;
    p.packageManagerPath = "/usr/bin/apt-get";
    p.homeDirectory = "/home/dev";
    return p;
}
} // namespace

TEST(SdkArtifactName_matches_the_workflow) {
    REQUIRE_EQ(SdkArtifactName(Platform::Linux, "0.9.147", "x86_64"),
               std::string("UltraCanvas-SDK-Linux-0.9.147-x86_64"));
    REQUIRE_EQ(SdkArchiveName(Platform::MacOS, "0.9.147", "arm64"),
               std::string("UltraCanvas-SDK-MacOS-0.9.147-arm64.tar.gz"));
    REQUIRE_EQ(SdkArchiveName(Platform::Windows, "0.9.147", "x86_64"),
               std::string("UltraCanvas-SDK-Windows-0.9.147-x86_64.zip"));
    REQUIRE_EQ(SdkArchiveName(Platform::Linux, "0.9.147", "x86_64"),
               std::string("UltraCanvas-SDK-Linux-0.9.147-x86_64.tar.xz"));
    REQUIRE_EQ(SdkDownloadBase(), std::string("https://start.ultraos.eu/pub/"));
    // The layout publish-sdk-website uploads: <base><version>/<archive>.
    REQUIRE_EQ(SdkDownloadUrl(Platform::Linux, "0.9.465", "x86_64"),
               std::string("https://start.ultraos.eu/pub/0.9.465/UltraCanvas-SDK-Linux-0.9.465-x86_64.tar.xz"));
    REQUIRE_EQ(SdkDownloadUrl(Platform::MacOS, "0.9.465", "arm64"),
               std::string("https://start.ultraos.eu/pub/0.9.465/UltraCanvas-SDK-MacOS-0.9.465-arm64.tar.gz"));
    REQUIRE_EQ(SdkDownloadUrl(Platform::Windows, "0.9.465", "arm64"),
               std::string("https://start.ultraos.eu/pub/0.9.465/UltraCanvas-SDK-Windows-0.9.465-arm64.zip"));
    REQUIRE_EQ(SdkChecksumsUrl("0.9.465"), std::string("https://start.ultraos.eu/pub/0.9.465/SHA256SUMS"));
    REQUIRE_EQ(SdkDownloadUrl(Platform::Linux, "1.0.0", "arm64", "http://127.0.0.1:8080/pub/"),
               std::string("http://127.0.0.1:8080/pub/1.0.0/UltraCanvas-SDK-Linux-1.0.0-arm64.tar.xz"));
    REQUIRE_EQ(SdkUnpackedFolder("/home/me/Downloads/UltraCanvas-SDK-Linux-1.0.0-arm64.tar.xz"),
               std::string("/home/me/Downloads/UltraCanvas-SDK-Linux-1.0.0-arm64"));
    REQUIRE_EQ(SdkUnpackedFolder("C:/dl/UltraCanvas-SDK-Windows-1.0.0-x86_64.zip"),
               std::string("C:/dl/UltraCanvas-SDK-Windows-1.0.0-x86_64"));
    REQUIRE_EQ(SdkUnpackedFolder("sdk.tar.gz"), std::string("sdk"));
    REQUIRE_EQ(SdkReleasePage("0.9.211"),
               std::string("https://github.com/ULTRA-OS-Project/UltraCanvas/releases/tag/v0.9.211"));
    REQUIRE(!FrameworkVersion().empty());
}

TEST(BuildPlan_installs_only_what_the_checks_miss) {
    const SystemProfile profile = UbuntuProfile();
    Choices choices;
    choices.platform = Platform::Linux;
    std::vector<CheckResult> checks(3);
    checks[0].dependencyId = "cmake"; checks[0].checked = true; checks[0].present = true;
    checks[0].packageName = "cmake";
    checks[1].dependencyId = "cairo"; checks[1].checked = true; checks[1].present = false;
    checks[1].packageName = "libcairo2-dev";
    checks[2].dependencyId = "pango"; checks[2].checked = true; checks[2].present = true;
    checks[2].versionOk = false; checks[2].packageName = "libpango1.0-dev";

    const Plan plan = BuildPlan(profile, choices, checks);
    REQUIRE_EQ(plan.MissingCount(), size_t(2));
    REQUIRE(!plan.steps.empty());
    const PlanStep& install = plan.steps.front();
    REQUIRE(install.kind == StepKind::Install);
    REQUIRE_EQ(install.argv[0], std::string("/usr/bin/apt-get"));
    bool cairo = false, pango = false, cmake = false;
    for (const auto& a : install.argv) {
        cairo |= a == "libcairo2-dev";
        pango |= a == "libpango1.0-dev";
        cmake |= a == "cmake";
    }
    REQUIRE(cairo);
    REQUIRE(pango);
    REQUIRE(!cmake);
}

TEST(BuildPlan_leaves_out_what_is_switched_off) {
    const SystemProfile profile = UbuntuProfile();
    Choices choices;
    choices.platform = Platform::Linux;
    std::vector<CheckResult> checks(2);
    checks[0].dependencyId = "cairo"; checks[0].checked = true; checks[0].present = false;
    checks[0].packageName = "libcairo2-dev";
    checks[1].dependencyId = "pango"; checks[1].checked = true; checks[1].present = false;
    checks[1].packageName = "libpango1.0-dev";

    choices.SetSkipped("cairo", true);
    choices.SetSkipped("cairo", true);
    REQUIRE_EQ(choices.skipped.size(), size_t(1));
    Plan plan = BuildPlan(profile, choices, checks);
    REQUIRE_EQ(plan.MissingCount(), size_t(2));
    REQUIRE_EQ(plan.SkippedCount(), size_t(1));
    REQUIRE(plan.steps.front().kind == StepKind::Install);
    bool cairo = false, pango = false;
    for (const auto& a : plan.steps.front().argv) {
        cairo |= a == "libcairo2-dev";
        pango |= a == "libpango1.0-dev";
    }
    REQUIRE(!cairo);
    REQUIRE(pango);
    REQUIRE(RenderReport(plan).find("switched off, not installed") != std::string::npos);

    // Both off: no install step at all.
    choices.SetSkipped("pango", true);
    plan = BuildPlan(profile, choices, checks);
    REQUIRE(plan.steps.front().kind != StepKind::Install);

    // Back on.
    choices.SetSkipped("cairo", false);
    REQUIRE(!choices.Skips("cairo"));
    REQUIRE(BuildPlan(profile, choices, checks).steps.front().kind == StepKind::Install);
}

TEST(BuildPlan_on_Windows_without_MSYS2_sets_it_up_first) {
    SystemProfile profile;
    profile.platform = Platform::Windows;
    profile.architecture = "x86_64";
    REQUIRE(InstallingPackageManager(profile) == PackageManager::Msys2Pacman);
    Choices choices;
    choices.platform = Platform::Windows;
    std::vector<CheckResult> checks(2);
    checks[0].dependencyId = "cmake"; checks[0].checked = true;
    checks[0].packageName = "mingw-w64-clang-x86_64-cmake";
    checks[1].dependencyId = "git"; checks[1].checked = true; checks[1].present = true;
    checks[1].packageName = "git";

    const Plan plan = BuildPlan(profile, choices, checks);
    REQUIRE(plan.steps.size() >= 4);
    REQUIRE_EQ(plan.steps[0].argv[0], std::string("winget"));
    REQUIRE(plan.steps[0].setsUpPackageManager);
    REQUIRE_EQ(plan.steps[1].argv[0], std::string("C:/msys64/usr/bin/bash.exe"));
    REQUIRE(plan.steps[1].mayFail);
    REQUIRE(!plan.steps[2].mayFail);
    const PlanStep& pacman = plan.steps[3];
    REQUIRE(pacman.kind == StepKind::Install);
    REQUIRE(!pacman.setsUpPackageManager);
    REQUIRE_EQ(pacman.argv[0], std::string("C:/msys64/usr/bin/pacman.exe"));
    REQUIRE_EQ(pacman.argv.back(), std::string("mingw-w64-clang-x86_64-cmake"));

    const std::string preview = InstallPreview(plan);
    REQUIRE(preview.find("MSYS2 is not installed: Install sets it up with winget") == 0);
    REQUIRE(preview.find("\nwinget install --id MSYS2.MSYS2") != std::string::npos);
    REQUIRE(preview.find("pacman.exe -S --needed --noconfirm mingw-w64-clang-x86_64-cmake") != std::string::npos);

    // With MSYS2 there, no set-up steps.
    profile.msysPrefix = "C:/msys64";
    profile.packageManager = PackageManager::Msys2Pacman;
    profile.packageManagerPath = "C:/msys64/usr/bin/pacman.exe";
    const Plan found = BuildPlan(profile, choices, checks);
    for (const auto& step : found.steps) REQUIRE(!step.setsUpPackageManager);
    // ...but it is updated before pacman -S: old package lists 404.
    REQUIRE(found.steps.size() >= 3);
    REQUIRE_EQ(found.steps[0].argv[0], std::string("C:/msys64/usr/bin/bash.exe"));
    REQUIRE_EQ(found.steps[0].argv.back(), std::string("pacman -Syuu --noconfirm"));
    REQUIRE(found.steps[0].mayFail);
    REQUIRE(!found.steps[1].mayFail);
    REQUIRE_EQ(found.steps[2].argv[0], std::string("C:/msys64/usr/bin/pacman.exe"));
    REQUIRE(InstallPreview(found).find("Install updates MSYS2, installs the 1 missing") == 0);
}

#if !defined(_WIN32)
TEST(RunStep_hands_over_the_lines_as_they_come) {
    PlanStep step;
    step.kind = StepKind::Install;
    step.argv = { "/bin/sh", "-c", "printf 'one\\ntwo\\r'; printf 'err\\n' >&2; printf three" };
    std::vector<std::string> lines;
    const RunResult result = RunStep(step, UbuntuProfile(), [&](const std::string& line) { lines.push_back(line); });
    REQUIRE(result.Succeeded());
    REQUIRE_EQ(lines.size(), size_t(4));
    REQUIRE(std::find(lines.begin(), lines.end(), "one") != lines.end());
    REQUIRE(std::find(lines.begin(), lines.end(), "two") != lines.end());
    REQUIRE(std::find(lines.begin(), lines.end(), "err") != lines.end());
    REQUIRE_EQ(lines.back(), std::string("three"));
    REQUIRE(result.output.find("one\ntwo") == 0);
}
#endif

TEST(BuildPlan_for_another_platform_lists_everything) {
    const SystemProfile profile = UbuntuProfile();
    Choices choices;
    choices.platform = Platform::Windows;
    const Plan plan = BuildPlan(profile, choices, {});
    REQUIRE(plan.steps.front().kind == StepKind::Install);
    REQUIRE_EQ(plan.steps.front().argv[0], std::string("pacman"));
    bool clang = false;
    for (const auto& a : plan.steps.front().argv) clang |= a == "mingw-w64-clang-x86_64-clang";
    REQUIRE(clang);
    bool msysNote = false;
    for (const auto& n : plan.notes) msysNote |= n.find("MSYS2") != std::string::npos;
    REQUIRE(msysNote);
    // The SDK step names the Windows archive.
    bool sdk = false;
    for (const auto& s : plan.steps) sdk |= s.kind == StepKind::Download && s.title.find("SDK-Windows") != std::string::npos;
    REQUIRE(sdk);
}

TEST(BuildPlan_follows_the_framework_and_ai_choices) {
    const SystemProfile profile = UbuntuProfile();
    Choices choices;
    choices.platform = Platform::Linux;
    choices.useSdk = false;
    choices.useAi = true;
    choices.cloudOnly = true;
    choices.projectFolder = "/home/dev/MyApp";
    const Plan plan = BuildPlan(profile, choices, {});
    bool clone = false, download = false, scaffold = false, ai = false;
    for (const auto& s : plan.steps) {
        clone |= s.kind == StepKind::Clone;
        download |= s.kind == StepKind::Download;
        scaffold |= s.kind == StepKind::Scaffold;
        ai |= s.kind == StepKind::Manual && s.title.find("GitHub") != std::string::npos;
    }
    REQUIRE(clone);
    REQUIRE(!download);
    REQUIRE(scaffold);
    REQUIRE(ai);
}

TEST(RenderReport_and_DisplayCommand) {
    const SystemProfile profile = UbuntuProfile();
    Choices choices;
    choices.platform = Platform::Linux;
    const Plan plan = BuildPlan(profile, choices, {});
    const std::string report = RenderReport(plan);
    REQUIRE(report.find("Ubuntu 24.04 LTS") != std::string::npos);
    REQUIRE(report.find("\nPlan\n") != std::string::npos);
    REQUIRE(report.find("sudo /usr/bin/apt-get install -y") != std::string::npos);
    REQUIRE_EQ(DisplayCommand({ "tar", "-xf", "my archive.tar.gz" }, false),
               std::string("tar -xf \"my archive.tar.gz\""));
}

// ===== THE SYSTEM THE SDK IS FOR =====
TEST(SdkFitsSystem_is_ubuntu_22_04_and_what_is_built_on_it) {
    SystemProfile p = UbuntuProfile();
    p.ubuntuCodename = "jammy";
    REQUIRE(SdkFitsSystem(p));
    p.distributionId = "linuxmint";   // Mint 21 carries UBUNTU_CODENAME=jammy
    REQUIRE(SdkFitsSystem(p));
    p.ubuntuCodename = "noble";
    REQUIRE(!SdkFitsSystem(p));
    p.distributionId = "debian";      // no UBUNTU_CODENAME at all
    p.ubuntuCodename.clear();
    REQUIRE(!SdkFitsSystem(p));

    // Not known: no warning on a guess.
    p.distributionId.clear();
    REQUIRE(SdkFitsSystem(p));
    // The other platforms' SDKs carry their libraries.
    for (Platform other : { Platform::Windows, Platform::MacOS }) {
        SystemProfile q;
        q.platform = other;
        REQUIRE(SdkFitsSystem(q));
        REQUIRE(SdkSystemWarning(q).empty());
    }
}

TEST(SdkSystemWarning_names_both_systems_and_the_way_that_works) {
    SystemProfile p = UbuntuProfile();
    p.ubuntuCodename = "jammy";
    REQUIRE(SdkSystemWarning(p).empty());
    p.ubuntuCodename = "noble";
    const std::string warning = SdkSystemWarning(p);
    REQUIRE(warning.find("made for Ubuntu 22.04") != std::string::npos);
    REQUIRE(warning.find("Ubuntu 24.04 LTS") != std::string::npos);
    REQUIRE(warning.find("clone, built from source") != std::string::npos);
    // Without a pretty name, the distribution's id.
    p.osName.clear();
    p.distributionId = "arch";
    p.ubuntuCodename.clear();
    REQUIRE(SdkSystemWarning(p).find("runs arch,") != std::string::npos);
}

TEST(RenderReport_warns_before_the_plan_where_the_sdk_does_not_fit) {
    SystemProfile p = UbuntuProfile();
    p.ubuntuCodename = "noble";
    Choices choices;
    choices.platform = Platform::Linux;
    std::string report = RenderReport(BuildPlan(p, choices, {}));
    const size_t at = report.find("  Warning: The prebuilt SDK is made for Ubuntu 22.04");
    REQUIRE(at != std::string::npos);
    REQUIRE(at < report.find("\nPlan\n"));   // --check stops there

    // Built from source: nothing to warn about.
    choices.useSdk = false;
    REQUIRE(RenderReport(BuildPlan(p, choices, {})).find("Warning:") == std::string::npos);
    // Nor for another platform's plan, or on the release the SDK is for.
    choices.useSdk = true;
    choices.platform = Platform::Windows;
    REQUIRE(RenderReport(BuildPlan(p, choices, {})).find("Warning:") == std::string::npos);
    choices.platform = Platform::Linux;
    p.ubuntuCodename = "jammy";
    REQUIRE(RenderReport(BuildPlan(p, choices, {})).find("Warning:") == std::string::npos);
}

TEST(ChecksumFor_reads_sha256sum_output) {
    // What scripts/upload-sdk-website.sh writes: sha256sum's text mode,
    // two spaces; binary mode's '*', upper case and CRLF are read as well.
    const std::string sums =
        "0f343b0931126a20f133d67c2b018a3b1e9c8e7f4b56d2b8a1c9e0f1d2c3b4a5  UltraCanvas-SDK-Linux-0.9.465-arm64.tar.xz\n"
        "1111111111111111111111111111111111111111111111111111111111111111  UltraCanvas-SDK-Linux-0.9.465-x86_64.tar.xz\n"
        "ABCDEFABCDEFABCDEFABCDEFABCDEFABCDEFABCDEFABCDEFABCDEFABCDEFABCD *UltraCanvas-SDK-Windows-0.9.465-x86_64.zip\r\n"
        "not a line at all\n"
        "2222222222222222222222222222222222222222222222222222222222222222  UltraCanvas-SDK-MacOS-0.9.465-arm64.tar.gz.part\n";
    REQUIRE_EQ(ChecksumFor(sums, "UltraCanvas-SDK-Linux-0.9.465-x86_64.tar.xz"),
               std::string("1111111111111111111111111111111111111111111111111111111111111111"));
    REQUIRE_EQ(ChecksumFor(sums, "UltraCanvas-SDK-Windows-0.9.465-x86_64.zip"),
               std::string("abcdefabcdefabcdefabcdefabcdefabcdefabcdefabcdefabcdefabcdefabcd"));
    // A name is matched whole: neither a prefix nor a longer name counts.
    REQUIRE(ChecksumFor(sums, "UltraCanvas-SDK-Linux-0.9.465-x86_64.tar").empty());
    REQUIRE(ChecksumFor(sums, "UltraCanvas-SDK-MacOS-0.9.465-arm64.tar.gz").empty());
    REQUIRE(ChecksumFor("", "anything").empty());
}

TEST(DownloadSdk_fails_cleanly_without_a_server) {
    // No network needed: a folder that does not exist, then a port nothing
    // listens on. Either way ok is false, the error says so, and no file is
    // left in the folder.
    const SdkDownloadResult missing = DownloadSdk(Platform::Linux, "0.9.465", "x86_64",
                                                  "/nonexistent/ultracanvasstart-test");
    REQUIRE(!missing.ok);
    REQUIRE(!missing.error.empty());
    if (!SdkDownloadAvailable()) return;   // a build without UltraNet stops here
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "ucs-download-test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const SdkDownloadResult refused = DownloadSdk(Platform::Linux, "0.9.465", "x86_64",
                                                  UltraCanvas::PathToUtf8(dir), {}, "http://127.0.0.1:1/pub/");
    REQUIRE(!refused.ok);
    REQUIRE(refused.error.find("http://127.0.0.1:1/pub/0.9.465/SHA256SUMS") != std::string::npos);
    REQUIRE(fs::is_empty(dir));
    fs::remove_all(dir);
}

TEST(ParseLatestVersion_reads_the_first_line) {
    // What scripts/upload-sdk-website.sh writes, and what an editor might.
    REQUIRE_EQ(ParseLatestVersion("0.9.604\n"), std::string("0.9.604"));
    REQUIRE_EQ(ParseLatestVersion("\xEF\xBB\xBF  0.9.604 \r\n"), std::string("0.9.604"));
    REQUIRE_EQ(ParseLatestVersion("\n\n1.0.0\nsomething after\n"), std::string("1.0.0"));
    // Anything else names no version: a page, a partial number, words.
    REQUIRE(ParseLatestVersion("<html><body>Not Found</body></html>").empty());
    REQUIRE(ParseLatestVersion("0.9").empty());
    REQUIRE(ParseLatestVersion("0.9.604 beta").empty());
    REQUIRE(ParseLatestVersion("v0.9.604").empty());
    REQUIRE(ParseLatestVersion("").empty());
    REQUIRE_EQ(SdkLatestUrl(), std::string("https://start.ultraos.eu/pub/LATEST"));
    REQUIRE_EQ(SdkLatestUrl("http://127.0.0.1:8000/pub/"), std::string("http://127.0.0.1:8000/pub/LATEST"));
}

TEST(StartAppDownloadUrl_names_the_release_asset) {
    REQUIRE_EQ(StartAppArchiveName(Platform::Linux, "0.9.604", "arm64"),
               std::string("UltraCanvasStart-Linux-0.9.604-arm64.tar.xz"));
    REQUIRE_EQ(StartAppArchiveName(Platform::Windows, "0.9.604", "x86_64"),
               std::string("UltraCanvasStart-Windows-0.9.604-x86_64.zip"));
    REQUIRE_EQ(StartAppArchiveName(Platform::MacOS, "0.9.604", "arm64"),
               std::string("UltraCanvasStart-MacOS-0.9.604-arm64.dmg"));
    REQUIRE_EQ(StartAppDownloadUrl(Platform::Linux, "0.9.604", "x86_64"),
               std::string("https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/v0.9.604/"
                           "UltraCanvasStart-Linux-0.9.604-x86_64.tar.xz"));
}

TEST(CheckSdkUpdate_fails_cleanly_without_a_server) {
    const SdkUpdateCheck check = CheckSdkUpdate(Platform::Linux, "0.9.465", "x86_64", "http://127.0.0.1:1/pub/");
    REQUIRE(!check.ok);
    REQUIRE(!check.newer);
    REQUIRE_EQ(check.installed, std::string("0.9.465"));
    // Without UltraNet it says the build cannot ask; with it, that the
    // address could not be reached. Either way the address is named.
    REQUIRE(check.error.find("http://127.0.0.1:1/pub/LATEST") != std::string::npos);
}

TEST(SdkPlatformLatestUrl_is_the_platforms_own_file) {
    // The names scripts/upload-sdk-website.sh writes.
    REQUIRE_EQ(SdkPlatformLatestUrl(Platform::MacOS, "arm64"),
               std::string("https://start.ultraos.eu/pub/LATEST-MacOS-arm64"));
    REQUIRE_EQ(SdkPlatformLatestUrl(Platform::Windows, "x86_64", "http://127.0.0.1:8000/pub/"),
               std::string("http://127.0.0.1:8000/pub/LATEST-Windows-x86_64"));
}

TEST(SdkVersionToOffer_is_the_available_version_when_newer) {
    SdkUpdateCheck check;
    check.ok = true;
    check.latest = "0.9.816";
    check.available = "0.9.813";
    REQUIRE_EQ(SdkVersionToOffer(check, "0.9.800"), std::string("0.9.813"));
    REQUIRE_EQ(SdkVersionToOffer(check, ""), std::string("0.9.813"));
    REQUIRE(SdkVersionToOffer(check, "0.9.813").empty());
    REQUIRE(SdkVersionToOffer(check, "0.9.814").empty());
    check.available.clear();
    REQUIRE(SdkVersionToOffer(check, "0.9.800").empty());
}

#if defined(ULTRACANVAS_HAS_NET) && ULTRACANVAS_HAS_NET
namespace {
struct Answer { int status; std::string body; };

// A Mac's update check against a server that answers in this order (status 0:
// not at all), and must be asked for exactly these addresses under pub/.
SdkUpdateCheck AskOnMac(const std::vector<Answer>& answers, const std::vector<std::string>& addresses) {
    UltraNet_Initialize();
    std::vector<ultrasocial_test::ScriptedResponse> scripted;
    for (const Answer& answer : answers) scripted.push_back({ answer.status, answer.body, "text/plain", {} });
    ultrasocial_test::FakeHttpServer server(scripted);
    const SdkUpdateCheck check = CheckSdkUpdate(Platform::MacOS, "0.9.800", "arm64", server.BaseUrl() + "/pub/");
    server.Join();
    std::vector<std::string> asked;
    for (const auto& request : server.Requests()) asked.push_back(request.Path().substr(5));
    REQUIRE(asked == addresses);
    return check;
}

SdkUpdateCheck CheckOnMac(const std::vector<Answer>& answers, const std::vector<std::string>& addresses) {
    const SdkUpdateCheck check = AskOnMac(answers, addresses);
    REQUIRE(check.ok);
    REQUIRE(check.newer);
    return check;
}

// A SHA256SUMS with these archives, "Linux-0.9.816-x86_64.tar.xz" for one.
std::string Sums(const std::vector<std::string>& archives) {
    std::string text;
    for (const std::string& archive : archives) {
        text += std::string(64, 'a') + "  UltraCanvas-SDK-" + archive + "\n";
    }
    return text;
}
} // namespace

TEST(CheckSdkUpdate_takes_the_newest_version_when_it_has_the_archive) {
    const SdkUpdateCheck check = CheckOnMac(
        { { 200, "0.9.816\n" }, { 200, Sums({ "Linux-0.9.816-x86_64.tar.xz", "MacOS-0.9.816-arm64.tar.gz" }) } },
        { "LATEST", "0.9.816/SHA256SUMS" });
    REQUIRE_EQ(check.available, std::string("0.9.816"));
}

TEST(CheckSdkUpdate_finds_the_newest_version_that_has_the_archive) {
    const SdkUpdateCheck check = CheckOnMac(
        { { 200, "0.9.816\n" }, { 200, Sums({ "Linux-0.9.816-x86_64.tar.xz" }) },
          { 200, "0.9.813\n" }, { 200, Sums({ "MacOS-0.9.813-arm64.tar.gz" }) } },
        { "LATEST", "0.9.816/SHA256SUMS", "LATEST-MacOS-arm64", "0.9.813/SHA256SUMS" });
    REQUIRE_EQ(check.latest, std::string("0.9.816"));
    REQUIRE_EQ(check.archive, std::string("UltraCanvas-SDK-MacOS-0.9.816-arm64.tar.gz"));
    REQUIRE_EQ(check.available, std::string("0.9.813"));
}

TEST(CheckSdkUpdate_asks_again_while_the_server_does_not_answer) {
    const SdkUpdateCheck check = CheckOnMac(
        { { 0, "" }, { 200, "0.9.816\n" },
          { 503, "Busy" }, { 200, Sums({ "Linux-0.9.816-x86_64.tar.xz" }) },
          { 0, "" }, { 503, "Busy" }, { 200, "0.9.813\n" },
          { 0, "" }, { 200, Sums({ "MacOS-0.9.813-arm64.tar.gz" }) } },
        { "LATEST", "LATEST", "0.9.816/SHA256SUMS", "0.9.816/SHA256SUMS",
          "LATEST-MacOS-arm64", "LATEST-MacOS-arm64", "LATEST-MacOS-arm64",
          "0.9.813/SHA256SUMS", "0.9.813/SHA256SUMS" });
    REQUIRE_EQ(check.available, std::string("0.9.813"));
    REQUIRE(check.error.empty());
}

TEST(CheckSdkUpdate_says_that_the_server_did_not_answer) {
    // Three times, then the check has failed - it is not "no archive".
    const std::string linuxOnly = Sums({ "Linux-0.9.816-x86_64.tar.xz" });
    const SdkUpdateCheck sums = AskOnMac(
        { { 200, "0.9.816\n" }, { 0, "" }, { 0, "" }, { 0, "" } },
        { "LATEST", "0.9.816/SHA256SUMS", "0.9.816/SHA256SUMS", "0.9.816/SHA256SUMS" });
    REQUIRE(!sums.ok);
    REQUIRE(sums.error.find("did not answer") != std::string::npos);
    REQUIRE(sums.error.find("0.9.816/SHA256SUMS") != std::string::npos);
    REQUIRE(SdkVersionToOffer(sums, "0.9.800").empty());

    const SdkUpdateCheck named = AskOnMac(
        { { 200, "0.9.816\n" }, { 200, linuxOnly }, { 0, "" }, { 0, "" }, { 0, "" } },
        { "LATEST", "0.9.816/SHA256SUMS", "LATEST-MacOS-arm64", "LATEST-MacOS-arm64", "LATEST-MacOS-arm64" });
    REQUIRE(!named.ok);
    REQUIRE(named.error.find("LATEST-MacOS-arm64") != std::string::npos);

    const SdkUpdateCheck busy = AskOnMac(
        { { 200, "0.9.816\n" }, { 200, linuxOnly }, { 200, "0.9.813\n" },
          { 503, "" }, { 503, "" }, { 503, "" } },
        { "LATEST", "0.9.816/SHA256SUMS", "LATEST-MacOS-arm64",
          "0.9.813/SHA256SUMS", "0.9.813/SHA256SUMS", "0.9.813/SHA256SUMS" });
    REQUIRE(!busy.ok);
    REQUIRE(busy.error.find("answered 503") != std::string::npos);
}

TEST(DownloadSdk_asks_again_while_the_server_does_not_answer) {
    namespace fs = std::filesystem;
    UltraNet_Initialize();
    const fs::path dir = fs::temp_directory_path() / "ucs-download-again-test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const std::string name = "UltraCanvas-SDK-Linux-0.9.816-x86_64.tar.xz";
    // The SHA-256 of "abc".
    const std::string sums = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad  " + name + "\n";
    ultrasocial_test::FakeHttpServer server({ { 0, "", "text/plain", {} }, { 200, sums, "text/plain", {} },
                                              { 0, "", "text/plain", {} }, { 200, "abc", "text/plain", {} } });
    const SdkDownloadResult result = DownloadSdk(Platform::Linux, "0.9.816", "x86_64",
                                                 UltraCanvas::PathToUtf8(dir), {}, server.BaseUrl() + "/pub/");
    server.Join();
    REQUIRE_EQ(result.error, std::string());
    REQUIRE(result.ok);
    REQUIRE_EQ(server.Requests().size(), size_t(4));
    REQUIRE_EQ(fs::file_size(dir / name), std::uintmax_t(3));
    fs::remove_all(dir);
}

TEST(CheckSdkUpdate_offers_nothing_a_platforms_file_cannot_back) {
    const std::string linuxOnly = Sums({ "Linux-0.9.816-x86_64.tar.xz" });
    // No such file, as on a server filled before there was one.
    REQUIRE(CheckOnMac({ { 200, "0.9.816\n" }, { 200, linuxOnly }, { 404, "Not Found" } },
                       { "LATEST", "0.9.816/SHA256SUMS", "LATEST-MacOS-arm64" }).available.empty());
    // A version above LATEST, which was set back from it.
    REQUIRE(CheckOnMac({ { 200, "0.9.816\n" }, { 200, linuxOnly }, { 200, "0.9.817\n" } },
                       { "LATEST", "0.9.816/SHA256SUMS", "LATEST-MacOS-arm64" }).available.empty());
    // A version that is gone, or lacks the archive after all.
    REQUIRE(CheckOnMac({ { 200, "0.9.816\n" }, { 200, linuxOnly }, { 200, "0.9.813\n" }, { 404, "Not Found" } },
                       { "LATEST", "0.9.816/SHA256SUMS", "LATEST-MacOS-arm64", "0.9.813/SHA256SUMS" })
                .available.empty());
}
#endif

TEST(UnpackStep_uses_tar) {
    const PlanStep step = UnpackStep("/tmp/sdk.tar.gz", "/tmp/out");
    REQUIRE(step.kind == StepKind::Unpack);
    REQUIRE_EQ(step.argv[0], std::string("tar"));
    REQUIRE_EQ(step.argv.back(), std::string("/tmp/out"));
}

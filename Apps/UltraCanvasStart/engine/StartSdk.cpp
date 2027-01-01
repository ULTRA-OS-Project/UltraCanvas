// Apps/UltraCanvasStart/engine/StartSdk.cpp
// Version: 0.7.0 - a request the server does not answer is asked again, and a check it
//                  left unanswered fails instead of finding no archive
// Version: 0.6.0 - SdkFitsSystem, SdkSystemWarning
// Version: 0.5.0 - CheckSdkUpdate falls back to LATEST-<OS>-<arch>, the newest
//                  version with this machine's archive; SdkVersionToOffer
// Version: 0.4.0 - CheckSdkUpdate (pub/LATEST), SdkPrefixVersion, StartAppDownloadUrl
// Version: 0.3.0 - DownloadSdk from start.ultraos.eu/pub, checked against SHA256SUMS
// Version: 0.2.0 - SdkDownloadPage is the UltraOS download page; no download here
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "StartSdk.h"

#include "UltraCanvasUtils.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCrypt/UltraCryptCore.h"
#if defined(ULTRACANVAS_HAS_NET) && ULTRACANVAS_HAS_NET
#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetHttp.h"
#endif

#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <thread>

namespace fs = std::filesystem;

namespace UltraCanvasStart {

namespace {
constexpr const char* kRepository = "ULTRA-OS-Project/UltraCanvas";

std::string SdkOsName(Platform platform) {
    switch (platform) {
        case Platform::Linux:   return "Linux";
        case Platform::MacOS:   return "MacOS";
        case Platform::Windows: return "Windows";
        default:                return "Unknown";
    }
}

#if defined(ULTRACANVAS_HAS_NET) && ULTRACANVAS_HAS_NET
// Whether the same request can go better in a moment: nothing answered, or
// the server answered that it is in trouble (5xx). Not a reply that stays what
// it is (404), a certificate that does not hold, or a transfer that broke off
// after the reply had begun - a large archive is not fetched anew unasked.
bool WorthAskingAgain(const UltraNetResult& result) {
    if (result.httpStatus != 0) return result.httpStatus >= 500;
    switch (result.code) {
        case UltraNetResultCode::InvalidUrl:
        case UltraNetResultCode::UnsupportedScheme:
        case UltraNetResultCode::TlsCertificateInvalid:
        case UltraNetResultCode::TlsCertificateExpired:
        case UltraNetResultCode::TlsPublicKeyMismatch:
        case UltraNetResultCode::Cancelled:
        case UltraNetResultCode::InsufficientMemory:
        case UltraNetResultCode::NotInitialized:
            return false;
        default:
            return true;
    }
}

// The request, and twice more after a pause while it is WorthAskingAgain: one
// connection in fifty to start.ultraos.eu was reset on 2027-01-01.
template <typename Request>
UltraNetResult AskUpToThreeTimes(const Request& request) {
    UltraNetResult result = request();
    for (const int pauseMs : { 300, 1000 }) {
        if (result.success || !WorthAskingAgain(result)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(pauseMs));
        result = request();
    }
    return result;
}

// One of the server's small text files. Three tries of ten seconds take as
// long as the one of thirty that is the library's default.
UltraNetResult GetTextFile(const std::string& url, bool https, std::string& text) {
    UltraNetHttpOptions options;
    options.httpsOnlyRedirects = https;
    options.maxReceiveSize = 64 * 1024;
    options.timeoutMs = 10000;
    return AskUpToThreeTimes([&]() {
        UltraNetResponse response;
        const UltraNetResult result = UltraNet_HttpGet(url, response, options);
        text = result.success ? response.GetBodyAsString() : std::string();
        return result;
    });
}

// The server said that it has no such file - as opposed to saying nothing.
bool IsMissing(const UltraNetResult& result) {
    return !result.success && result.httpStatus >= 400 && result.httpStatus < 500;
}

// A failure that is not IsMissing, as a sentence for the person.
std::string WhyUnanswered(const std::string& url, const UltraNetResult& result) {
    if (result.httpStatus != 0 && WorthAskingAgain(result)) {
        return "The server is in trouble, try again later: " + url + " answered " +
               std::to_string(result.httpStatus) + ".";
    }
    return (WorthAskingAgain(result) ? "The server did not answer, try again: " : "Could not reach ") + url +
           (result.message.empty() ? "." : ": " + result.message);
}
#endif
} // namespace

std::string SdkArtifactName(Platform platform, const std::string& version,
                            const std::string& architecture) {
    return "UltraCanvas-SDK-" + SdkOsName(platform) + "-" + version + "-" + architecture;
}

std::string SdkArchiveName(Platform platform, const std::string& version,
                           const std::string& architecture) {
    // The extension the workflow's "Pack the SDK" step gives each platform.
    switch (platform) {
        case Platform::Windows: return SdkArtifactName(platform, version, architecture) + ".zip";
        case Platform::Linux:   return SdkArtifactName(platform, version, architecture) + ".tar.xz";
        default:                return SdkArtifactName(platform, version, architecture) + ".tar.gz";
    }
}

bool SdkFitsSystem(const SystemProfile& profile) {
    if (profile.platform != Platform::Linux) return true;
    if (profile.distributionId.empty() && profile.ubuntuCodename.empty()) return true;   // not known
    return profile.ubuntuCodename == kSdkUbuntuCodename;
}

std::string SdkSystemWarning(const SystemProfile& profile) {
    if (SdkFitsSystem(profile)) return {};
    const std::string system = profile.osName.empty() ? profile.distributionId : profile.osName;
    return "The prebuilt SDK is made for Ubuntu " + std::string(kSdkUbuntuVersion) + ". This computer runs " +
           (system.empty() ? std::string("another Linux") : system) +
           ", whose libraries have other versions: an application will most likely not build with the SDK here, "
           "or not start. Use a clone, built from source, instead.";
}

std::string SdkDownloadBase() {
    return "https://start.ultraos.eu/pub/";
}

std::string SdkDownloadUrl(Platform platform, const std::string& version,
                           const std::string& architecture, const std::string& base) {
    return base + version + "/" + SdkArchiveName(platform, version, architecture);
}

std::string SdkChecksumsUrl(const std::string& version, const std::string& base) {
    return base + version + "/SHA256SUMS";
}

std::string ChecksumFor(const std::string& sha256sums, const std::string& archiveName) {
    std::istringstream lines(sha256sums);
    std::string line;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        // "<64 hex><space><space or *><name>"
        if (line.size() < 66 || line[64] != ' ') continue;
        std::string hash = line.substr(0, 64);
        bool hex = true;
        for (char& c : hash) {
            if (!std::isxdigit(static_cast<unsigned char>(c))) { hex = false; break; }
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        if (!hex) continue;
        std::size_t name = 65;
        if (line[name] == ' ' || line[name] == '*') ++name;
        if (line.compare(name, std::string::npos, archiveName) == 0) return hash;
    }
    return {};
}

bool SdkDownloadAvailable() {
#if defined(ULTRACANVAS_HAS_NET) && ULTRACANVAS_HAS_NET
    return true;
#else
    return false;
#endif
}

SdkDownloadResult DownloadSdk(Platform platform, const std::string& version,
                              const std::string& architecture, const std::string& folder,
                              const SdkDownloadProgress& progress, const std::string& base) {
    SdkDownloadResult out;
    const std::string archiveName = SdkArchiveName(platform, version, architecture);
    const std::string archiveUrl = SdkDownloadUrl(platform, version, architecture, base);
    const std::string sumsUrl = SdkChecksumsUrl(version, base);
#if defined(ULTRACANVAS_HAS_NET) && ULTRACANVAS_HAS_NET
    std::error_code ec;
    const fs::path dir = UltraCanvas::PathFromUtf8(folder);
    if (folder.empty() || !fs::is_directory(dir, ec)) {
        out.error = "The folder " + folder + " does not exist.";
        return out;
    }
    if (!UltraNet_IsInitialized()) {
        const UltraNetResult init = UltraNet_Initialize();
        if (!init.success) {
            out.error = "The network library could not start: " + init.message;
            return out;
        }
    }
    // Plain http:// only for a test's own server; the real one is https://,
    // and a redirect must not take the download off TLS.
    const bool https = base.rfind("https://", 0) == 0;

    // 1. SHA256SUMS: says the version is there, and what the archive must be.
    std::string sumsText;
    const UltraNetResult sums = GetTextFile(sumsUrl, https, sumsText);
    if (!sums.success) {
        if (sums.httpStatus == 404) {
            out.error = "UltraCanvas " + version + " is not on " + base + " (yet): " + sumsUrl +
                        " answered 404.\n\nA release is uploaded a few minutes after its build; "
                        "the same archive is on " + SdkReleasePage(version) + ".";
        } else {
            out.error = WhyUnanswered(sumsUrl, sums);
        }
        return out;
    }
    const std::string expected = ChecksumFor(sumsText, archiveName);
    if (expected.empty()) {
        out.error = sumsUrl + " does not list " + archiveName +
                    ": this platform's SDK is missing from version " + version + ".";
        return out;
    }

    // 2. The archive, into <name>.part until it is known to be whole.
    const fs::path target = dir / UltraCanvas::PathFromUtf8(archiveName);
    const fs::path part = dir / UltraCanvas::PathFromUtf8(archiveName + ".part");
    UltraNetHttpRequest request;
    request.url = archiveUrl;
    request.options.httpsOnlyRedirects = https;
    request.options.outputFilePath = UltraCanvas::PathToUtf8(part);
    request.onDownloadProgress = progress;
    const UltraNetResult got = AskUpToThreeTimes([&request]() {
        UltraNetResponse response;
        return UltraNet_HttpRequest(request, response);
    });
    if (!got.success) {
        fs::remove(part, ec);
        out.error = got.httpStatus == 404
            ? archiveUrl + " answered 404, although SHA256SUMS lists it."
            : "The download of " + archiveUrl + " failed: " + got.message;
        return out;
    }

    // 3. The checksum. Without SHA-256 in this build (UltraCrypt without
    //    libsodium) the archive is kept, and the result says it is unchecked.
    out.sha256 = expected;
    if (UltraCrypt_IsHashAvailable(UltraCryptHashAlgorithm::SHA256)) {
        std::vector<uint8_t> digest;
        if (!UltraCrypt_HashFile(UltraCryptHashAlgorithm::SHA256, UltraCanvas::PathToUtf8(part), digest)) {
            fs::remove(part, ec);
            out.error = "Could not read the downloaded " + archiveName + " to check it.";
            return out;
        }
        const std::string actual = UltraCrypt_ToHex(digest);
        std::string lower = actual;
        for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (lower != expected) {
            fs::remove(part, ec);
            out.error = "The downloaded " + archiveName + " is not the published one: its SHA-256 is " +
                        lower + ", SHA256SUMS says " + expected + ". It was deleted; try again.";
            return out;
        }
        out.verified = true;
    }

    // 4. Whole: under its own name, over an older copy.
    fs::remove(target, ec);
    fs::rename(part, target, ec);
    if (ec) {
        out.error = "Could not rename " + UltraCanvas::PathToUtf8(part) + " to " + archiveName +
                    ": " + ec.message();
        fs::remove(part, ec);
        return out;
    }
    out.ok = true;
    out.archive = UltraCanvas::PathToUtf8(target);
    return out;
#else
    (void)progress;
    (void)folder;
    out.error = "This build of UltraCanvasStart has no network library: download " + archiveUrl +
                " in the browser and unpack it with Unpack...";
    return out;
#endif
}

// ===== UPDATES =====

namespace {
bool IsVersionTriple(const std::string& text) {
    static const std::regex kTriple("^[0-9]+\\.[0-9]+\\.[0-9]+$");
    return std::regex_match(text, kTriple);
}

std::string Trim(std::string text) {
    const char* space = " \t\r\n";
    const size_t first = text.find_first_not_of(space);
    if (first == std::string::npos) return {};
    const size_t last = text.find_last_not_of(space);
    return text.substr(first, last - first + 1);
}

std::string ReadSmallFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::string text;
    char buffer[4096];
    while (in && text.size() < 64 * 1024) {
        in.read(buffer, sizeof buffer);
        text.append(buffer, static_cast<size_t>(in.gcount()));
    }
    return text;
}
} // namespace

std::string SdkLatestUrl(const std::string& base) {
    return base + "LATEST";
}

std::string SdkPlatformLatestUrl(Platform platform, const std::string& architecture,
                                 const std::string& base) {
    return SdkLatestUrl(base) + "-" + SdkOsName(platform) + "-" + architecture;
}

std::string SdkVersionToOffer(const SdkUpdateCheck& check, const std::string& installed) {
    if (!check.ok || check.available.empty()) return {};
    return installed.empty() || CompareVersions(check.available, installed) > 0 ? check.available
                                                                                : std::string();
}

std::string ParseLatestVersion(const std::string& text) {
    std::string body = text;
    if (body.rfind("\xEF\xBB\xBF", 0) == 0) body.erase(0, 3);
    std::istringstream lines(body);
    std::string line;
    while (std::getline(lines, line)) {
        line = Trim(line);
        if (line.empty()) continue;
        return IsVersionTriple(line) ? line : std::string();
    }
    return {};
}

std::string ParsePackageVersion(const std::string& configVersionCmake) {
    static const std::regex kSet("set\\s*\\(\\s*PACKAGE_VERSION\\s+\"([0-9]+(\\.[0-9]+)*)\"\\s*\\)");
    std::smatch match;
    if (std::regex_search(configVersionCmake, match, kSet)) return match[1].str();
    return {};
}

std::string SdkPrefixVersion(const std::string& prefix) {
    if (prefix.empty()) return {};
    const fs::path root = UltraCanvas::PathFromUtf8(prefix);
    const std::string fromCmake = ParsePackageVersion(ReadSmallFile(
        root / UltraCanvas::PathFromUtf8("lib/cmake/UltraCanvas/UltraCanvasConfigVersion.cmake")));
    if (!fromCmake.empty()) return fromCmake;
    // UltraCanvas-SDK-<OS>-<version>-<arch>, as the archive unpacks.
    static const std::regex kName("^UltraCanvas-SDK-[A-Za-z]+-([0-9]+\\.[0-9]+\\.[0-9]+)-[A-Za-z0-9_]+$");
    std::string name = UltraCanvas::PathToUtf8(root.filename());
    if (name.empty()) name = UltraCanvas::PathToUtf8(root.parent_path().filename());
    std::smatch match;
    if (std::regex_match(name, match, kName)) return match[1].str();
    return {};
}

SdkUpdateCheck CheckSdkUpdate(Platform platform, const std::string& installed,
                              const std::string& architecture, const std::string& base) {
    SdkUpdateCheck out;
    out.installed = installed;
    const std::string latestUrl = SdkLatestUrl(base);
#if defined(ULTRACANVAS_HAS_NET) && ULTRACANVAS_HAS_NET
    if (!UltraNet_IsInitialized()) {
        const UltraNetResult init = UltraNet_Initialize();
        if (!init.success) {
            out.error = "The network library could not start: " + init.message;
            return out;
        }
    }
    const bool https = base.rfind("https://", 0) == 0;

    // 1. LATEST: the newest version the server has.
    std::string latestText;
    const UltraNetResult latest = GetTextFile(latestUrl, https, latestText);
    if (!latest.success) {
        out.error = latest.httpStatus == 404
            ? latestUrl + " answered 404: the server names no newest version yet."
            : WhyUnanswered(latestUrl, latest);
        return out;
    }
    out.latest = ParseLatestVersion(latestText);
    if (out.latest.empty()) {
        out.error = latestUrl + " does not name a version (x.y.z on its first line).";
        return out;
    }
    out.archive = SdkArchiveName(platform, out.latest, architecture);
    out.newer = installed.empty() || CompareVersions(out.latest, installed) > 0;

    // 2. Its SHA256SUMS: is there an archive for this machine? Asked even
    // when it is not newer, so a caller that later compares it with another
    // installed version (the window, after a Find...) still knows. From here
    // on, a file the server does not have is an answer; no answer is none,
    // and the check fails (out.error) rather than find no archive.
    const auto hasArchive = [&](const std::string& version) {
        const std::string url = SdkChecksumsUrl(version, base);
        std::string text;
        const UltraNetResult sums = GetTextFile(url, https, text);
        if (!sums.success && !IsMissing(sums)) out.error = WhyUnanswered(url, sums);
        return !ChecksumFor(text, SdkArchiveName(platform, version, architecture)).empty();
    };
    if (hasArchive(out.latest)) out.available = out.latest;
    if (!out.available.empty() || !out.error.empty()) {
        out.ok = out.error.empty();
        return out;
    }

    // 3. No: the newest version that has one. Never one above LATEST - that
    // was set back from it, so it is not to be offered.
    const std::string platformUrl = SdkPlatformLatestUrl(platform, architecture, base);
    std::string platformText;
    const UltraNetResult named = GetTextFile(platformUrl, https, platformText);
    if (!named.success && !IsMissing(named)) out.error = WhyUnanswered(platformUrl, named);
    const std::string version = ParseLatestVersion(platformText);
    if (!version.empty() && CompareVersions(version, out.latest) <= 0 && hasArchive(version)) {
        out.available = version;
    }
    out.ok = out.error.empty();
    return out;
#else
    (void)platform;
    (void)architecture;
    out.error = "This build of UltraCanvasStart has no network library: the newest version is named in " +
                latestUrl + ".";
    return out;
#endif
}

std::string StartAppArchiveName(Platform platform, const std::string& version,
                                const std::string& architecture) {
    const std::string name = "UltraCanvasStart-" + SdkOsName(platform) + "-" + version + "-" + architecture;
    switch (platform) {
        case Platform::Windows: return name + ".zip";
        case Platform::Linux:   return name + ".tar.xz";
        default:                return name + ".dmg";
    }
}

std::string StartAppDownloadUrl(Platform platform, const std::string& version,
                                const std::string& architecture) {
    return std::string("https://github.com/") + kRepository + "/releases/download/v" + version + "/" +
           StartAppArchiveName(platform, version, architecture);
}

std::string SdkReleasePage(const std::string& version) {
    return std::string("https://github.com/") + kRepository + "/releases/tag/v" + version;
}

PlanStep UnpackStep(const std::string& archive, const std::string& destination) {
    PlanStep step;
    step.kind = StepKind::Unpack;
    step.title = "Unpack the SDK";
    step.description = "Unpacks " + archive + " into " + destination;
    // GNU tar on Linux and bsdtar on macOS and Windows 10+ read a .tar.gz
    // and a .tar.xz by their contents (-xf, no compression flag); bsdtar
    // reads a .zip as well, and Windows ships it as tar.exe.
    step.argv = { "tar", "-xf", archive, "-C", destination };
    return step;
}

std::string SdkUnpackedFolder(const std::string& archive) {
    for (const char* ext : { ".tar.xz", ".tar.gz", ".zip" }) {
        const std::string suffix = ext;
        if (archive.size() > suffix.size() &&
            archive.compare(archive.size() - suffix.size(), suffix.size(), suffix) == 0) {
            return archive.substr(0, archive.size() - suffix.size());
        }
    }
    return archive;
}

std::string FindSdkPrefix(const std::string& destination) {
    std::error_code ec;
    const fs::path root = UltraCanvas::PathFromUtf8(destination);
    if (!fs::is_directory(root, ec)) return {};
    const fs::path config = UltraCanvas::PathFromUtf8("lib/cmake/UltraCanvas/UltraCanvasConfig.cmake");
    if (fs::is_regular_file(root / config, ec)) return UltraCanvas::PathToUtf8(root);
    for (const auto& entry : fs::directory_iterator(root, ec)) {
        if (entry.is_directory(ec) && fs::is_regular_file(entry.path() / config, ec)) {
            return UltraCanvas::PathToUtf8(entry.path());
        }
    }
    return {};
}

std::string FrameworkVersion() {
    return UltraCanvas::versionString;
}

} // namespace UltraCanvasStart

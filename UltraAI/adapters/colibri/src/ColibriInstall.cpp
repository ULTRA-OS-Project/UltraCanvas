// UltraAI/adapters/colibri/src/ColibriInstall.cpp
// Installing colibri where it is not (UltraAIColibri.h, "installing
// colibri"): a Python 3.10+ - found, or a pinned portable CPython
// downloaded and checked against its built-in SHA-256 - then colibri's
// prebuilt release, checked against the release's SHA256SUMS.txt, then
// colibri's own setup for the model the user picks, watched through the
// install-state.json it keeps.
// Version: 0.1.0
// Last Modified: 2026-12-14
// Author: UltraAI Module

#include "UltraAIColibri.h"
#include "ColibriInternal.h"

#ifdef ULTRAAI_COLIBRI_HAS_INSTALL
#include "UltraCanvasUtils.h"          // RunProcessCaptured
#include "UltraCrypt/UltraCryptCore.h"
#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetHttp.h"
#include "VirtualFS/VirtualFS.h"
#endif
#include "UltraCanvasPathUtf8.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <system_error>
#include <thread>
#include <utility>

namespace UltraAI {

namespace {

namespace fs = std::filesystem;
using nlohmann::json;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;

// ===== what is fetched =====

// The portable CPython: python-build-standalone's "install_only_stripped"
// build of one release, the same on every system. Its SHA-256 per system is
// built in, so a file that differs from the one checked here is refused
// whatever the server says. CPython 3.13 is what colibri's own checks run.
constexpr const char* kPythonVersion = "3.13.18";
constexpr const char* kPythonBuild   = "20261211";
constexpr const char* kPythonReleases =
    "https://github.com/astral-sh/python-build-standalone/releases/download/";

struct PinnedPython {
    const char* triple;
    const char* sha256;
};
constexpr PinnedPython kLinuxX64   = {"x86_64-unknown-linux-gnu",
    "611aa9224aa2888f72cb561e68938a16fd6fdfef92a2bbdaee439adf54b61dca"};
constexpr PinnedPython kLinuxArm64 = {"aarch64-unknown-linux-gnu",
    "6e0b9d535850b27141d953ebeec44a92e6bef5fe4e72987b14527e4942b1e6f9"};
constexpr PinnedPython kMacArm64   = {"aarch64-apple-darwin",
    "20f92cc152f5aa46ea47acace237833feb7c1b2a538e7845cca186aa69f99041"};
constexpr PinnedPython kWindowsX64 = {"x86_64-pc-windows-msvc",
    "4a00e4412e88a7fd2ca85331432f975f1da007e125b304a36c5b21a7a443bdfc"};

ColibriInstallPlatform PlatformOf(const char* releaseSuffix, const PinnedPython& python) {
    ColibriInstallPlatform p;
    p.supported     = true;
    p.releaseSuffix = releaseSuffix;
    p.pythonAsset   = std::string("cpython-") + kPythonVersion + "+" + kPythonBuild + "-" +
                      python.triple + "-install_only_stripped.tar.gz";
    // '+' is written %2B in the path, as GitHub's own links have it.
    p.pythonUrl     = std::string(kPythonReleases) + kPythonBuild + "/cpython-" + kPythonVersion +
                      "%2B" + kPythonBuild + "-" + python.triple + "-install_only_stripped.tar.gz";
    p.pythonSha256  = python.sha256;
    return p;
}

std::string Lowered(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

#ifdef ULTRAAI_COLIBRI_HAS_INSTALL

// ===== small helpers =====

bool Cancelled(const ColibriInstallOptions& options) {
    return options.cancel && options.cancel->load();
}

void Report(const ColibriInstallOptions& options, ColibriInstallStage stage,
            uint64_t done = 0, uint64_t total = 0, const std::string& item = {}) {
    if (!options.onProgress) return;
    ColibriInstallProgress progress;
    progress.stage = stage;
    progress.done  = done;
    progress.total = total;
    progress.item  = item;
    options.onProgress(progress);
}

std::string HomeOf(const ColibriInstallOptions& options) {
    return options.setupHome.empty() ? ColibriSetupHome() : options.setupHome;
}

ColibriInstallPlatform PlatformFor(const ColibriInstallOptions& options) {
    return options.platform ? *options.platform : ColibriInstallPlatformHere();
}

// A release tag or an asset name from a downloaded file: letters, digits,
// '.', '_', '-' and '+' only, so it cannot name a folder elsewhere.
bool SafeName(const std::string& name) {
    if (name.empty() || name == "." || name == "..") return false;
    return std::all_of(name.begin(), name.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '.' || c == '_' || c == '-' || c == '+';
    });
}

std::string ReadText(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

// "3.13.18" from "3.13.18"; whether it is at least 3.10.
bool PythonVersionUsable(const std::string& version) {
    int major = 0, minor = 0;
    char dot = 0;
    std::istringstream in(version);
    if (!(in >> major >> dot >> minor) || dot != '.') return false;
    return major > 3 || (major == 3 && minor >= 10);
}

// Lines "<64 hex>  [*]<name>", as sha256sum writes them: name -> hex.
std::vector<std::pair<std::string, std::string>> ParseSha256Sums(const std::string& text) {
    std::vector<std::pair<std::string, std::string>> sums;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.size() < 66) continue;
        const std::string hex = Lowered(line.substr(0, 64));
        if (!std::all_of(hex.begin(), hex.end(), [](unsigned char c) { return std::isxdigit(c); })) {
            continue;
        }
        size_t at = 64;
        if (line[at] != ' ' && line[at] != '\t') continue;
        while (at < line.size() && (line[at] == ' ' || line[at] == '\t')) ++at;
        if (at < line.size() && line[at] == '*') ++at;
        sums.emplace_back(line.substr(at), hex);
    }
    return sums;
}

// ===== downloads =====

bool UltraNetFetchFile(const std::string& url, const std::string& destPathUtf8,
                       const std::function<bool(uint64_t, uint64_t)>& onProgress,
                       std::string& outError) {
    // Asynchronous, so a cancel ends the transfer at once rather than when
    // the file is whole; the progress is reported from this thread.
    struct Shared {
        std::mutex mutex;
        std::condition_variable done;
        bool finished = false;
        UltraNetResponse response;
        std::atomic<int64_t> now{0};
        std::atomic<int64_t> total{0};
    };
    auto shared = std::make_shared<Shared>();
    UltraNetHttpRequest request;
    request.url    = url;
    request.method = UltraNetHttpMethod::Get;
    request.options.outputFilePath     = destPathUtf8;
    request.options.httpsOnlyRedirects = true;
    request.onDownloadProgress = [shared](int64_t now, int64_t total) {
        shared->now   = now;
        shared->total = total;
    };
    const UltraNetHandle handle = UltraNet_HttpRequestAsync(
        request, [shared](const UltraNetResponse& response) {
            std::lock_guard<std::mutex> lock(shared->mutex);
            shared->response = response;
            shared->finished = true;
            shared->done.notify_all();
        });
    bool stopped = false;
    std::unique_lock<std::mutex> lock(shared->mutex);
    while (!shared->finished) {
        shared->done.wait_for(lock, std::chrono::milliseconds(200));
        if (shared->finished || stopped) continue;
        lock.unlock();
        const int64_t now   = shared->now.load();
        const int64_t total = shared->total.load();
        const bool goOn = !onProgress || onProgress(static_cast<uint64_t>(std::max<int64_t>(now, 0)),
                                                    static_cast<uint64_t>(std::max<int64_t>(total, 0)));
        if (!goOn) {
            stopped = true;
            UltraNet_CancelRequest(handle);
        }
        lock.lock();
    }
    const UltraNetResponse response = shared->response;
    lock.unlock();
    if (stopped) {
        outError = "cancelled";
        return false;
    }
    if (!response.transferError.empty()) {
        outError = "the download of " + url + " failed: " + response.transferError;
        return false;
    }
    if (response.statusCode < 200 || response.statusCode >= 300) {
        outError = "the download of " + url + " failed with HTTP " +
                   std::to_string(response.statusCode);
        return false;
    }
    return true;
}

// Fetch `url` into `dest` through options.fetch (UltraNet without one),
// reporting `stage`. False with outError; "cancelled" when stopped.
bool Fetch(const ColibriInstallOptions& options, ColibriInstallStage stage, const std::string& url,
           const fs::path& dest, const std::string& item, std::string& outError) {
    std::error_code ec;
    fs::create_directories(dest.parent_path(), ec);
    fs::remove(dest, ec);
    const auto onProgress = [&](uint64_t done, uint64_t total) {
        Report(options, stage, done, total, item);
        return !Cancelled(options);
    };
    Report(options, stage, 0, 0, item);
    const bool ok = options.fetch ? options.fetch(url, PathToUtf8(dest), onProgress, outError)
                                  : UltraNetFetchFile(url, PathToUtf8(dest), onProgress, outError);
    if (Cancelled(options)) {
        fs::remove(dest, ec);
        outError = "cancelled";
        return false;
    }
    if (!ok) {
        fs::remove(dest, ec);
        if (outError.empty()) outError = "the download of " + url + " failed";
        return false;
    }
    if (!fs::is_regular_file(dest, ec)) {
        outError = "the download of " + url + " left no file";
        return false;
    }
    return true;
}

bool Sha256Of(const fs::path& path, std::string& outHex, std::string& outError) {
    std::vector<uint8_t> digest;
    const UltraCryptResult r = UltraCrypt_HashFile(UltraCryptHashAlgorithm::SHA256,
                                                   PathToUtf8(path), digest);
    if (!r.success) {
        outError = r.message.empty() ? std::string("SHA-256 is not available in this build")
                                     : r.message;
        return false;
    }
    outHex = Lowered(UltraCrypt_ToHex(digest));
    return true;
}

bool Unpack(const fs::path& archive, const fs::path& dest, std::string& outError) {
    std::error_code ec;
    fs::remove_all(dest, ec);
    fs::create_directories(dest, ec);
    // The manager registers its providers on Initialize, which an
    // application that never opened an archive has not called.
    VirtualFS::VirtualFSManager& vfs = VirtualFS::VirtualFSManager::Instance();
    if (!vfs.IsInitialized()) vfs.Initialize();
    VirtualFS::VirtualFSExtractOptions extract = VirtualFS::VirtualFSExtractOptions::Overwrite();
    extract.preservePermissions = true;
    extract.extractSymlinks     = true;
    std::string detail;
    const VirtualFS::VirtualFSResult r = VirtualFS::VirtualFS_ExtractAll(
        PathToUtf8(archive), PathToUtf8(dest), extract, nullptr, &detail);
    if (r != VirtualFS::VirtualFSResult::Ok) {
        outError = "cannot unpack " + PathToUtf8(archive.filename()) + ": " +
                   (detail.empty() ? VirtualFS::VirtualFSResultToString(r) : detail);
        return false;
    }
    return true;
}

// Every file directly in `folder` whose name has no '.' - colibri's engines
// and its `coli` - executable, as colibri's own unpacking leaves them (an
// archive packed on Windows records no mode bits).
void MarkProgramsExecutable([[maybe_unused]] const fs::path& folder) {
#if !defined(_WIN32)
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator(folder, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        if (PathToUtf8(entry.path().filename()).find('.') != std::string::npos) continue;
        fs::permissions(entry.path(),
                        fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec,
                        fs::perm_options::add, ec);
    }
#endif
}

// ===== Python =====

// The version a Python reports ("3.13.18"); empty when it does not start.
std::string VersionOf(const std::vector<std::string>& python) {
    std::vector<std::string> argv = python;
    argv.push_back("-I");
    argv.push_back("-c");
    argv.push_back("import sys; print('%d.%d.%d' % sys.version_info[:3])");
    const UltraCanvas::ProcessOutput run = UltraCanvas::RunProcessCaptured(argv, {});
    if (!run.Succeeded()) return {};
    std::string version(run.standardOutput.begin(), run.standardOutput.end());
    while (!version.empty() && std::isspace(static_cast<unsigned char>(version.back()))) {
        version.pop_back();
    }
    return version;
}

// The first Python 3.10+ of the candidates; false when none.
bool FindPython(const std::string& home, const std::string& configured,
                std::vector<std::string>& outPython, std::string& outVersion,
                std::string& outTried) {
    for (const std::vector<std::string>& candidate :
         colibri_detail::PythonCandidates(home, configured)) {
        const std::string version = VersionOf(candidate);
        if (!outTried.empty()) outTried += ", ";
        outTried += candidate.front() + (version.empty() ? std::string() : " " + version);
        if (PythonVersionUsable(version)) {
            outPython  = candidate;
            outVersion = version;
            return true;
        }
    }
    return false;
}

// The portable Python into <home>/python.
bool InstallPython(const ColibriInstallOptions& options, const std::string& home,
                   const ColibriInstallPlatform& platform, std::string& outError) {
    const fs::path root      = PathFromUtf8(home);
    const fs::path downloads = root / "downloads";
    if (!SafeName(platform.pythonAsset)) {
        outError = "the portable Python's file name is not usable";
        return false;
    }
    const fs::path archive = downloads / PathFromUtf8(platform.pythonAsset);
    if (!Fetch(options, ColibriInstallStage::DownloadingPython, platform.pythonUrl, archive,
               kPythonVersion, outError)) {
        return false;
    }
    std::error_code ec;
    std::string sha;
    if (!Sha256Of(archive, sha, outError)) return false;
    if (sha != Lowered(platform.pythonSha256)) {
        fs::remove(archive, ec);
        outError = "the Python download is not the expected file (its SHA-256 is " + sha +
                   "): nothing was installed";
        return false;
    }
    Report(options, ColibriInstallStage::UnpackingPython, 0, 0, platform.pythonAsset);
    const fs::path staging = root / "python.partial";
    if (!Unpack(archive, staging, outError)) {
        fs::remove_all(staging, ec);
        return false;
    }
    fs::remove(archive, ec);
    // The archive holds one folder, "python".
    const fs::path unpacked = staging / "python";
    if (!fs::is_directory(unpacked, ec)) {
        fs::remove_all(staging, ec);
        outError = "the Python archive has no python folder";
        return false;
    }
    const fs::path target = root / "python";
    fs::remove_all(target, ec);
    fs::rename(unpacked, target, ec);
    if (ec) {
        outError = "cannot move the Python into " + PathToUtf8(target) + ": " + ec.message();
        fs::remove_all(staging, ec);
        return false;
    }
    fs::remove_all(staging, ec);
    return true;
}

// ===== colibri's release =====

// The release's launcher, downloaded and unpacked unless it is there.
bool InstallRelease(const ColibriInstallOptions& options, const std::string& home,
                    const ColibriInstallPlatform& platform, ColibriRuntime& runtime) {
    const fs::path root      = PathFromUtf8(home);
    const fs::path downloads = root / "downloads";
    std::string base = options.releasesUrl;
    while (!base.empty() && base.back() == '/') base.pop_back();
    if (!options.releaseTag.empty() && !SafeName(options.releaseTag)) {
        runtime.error = "\"" + options.releaseTag + "\" is not a release tag";
        return false;
    }

    // SHA256SUMS.txt names every archive of the release with its tag, so it
    // says which release "latest" is as well.
    Report(options, ColibriInstallStage::FindingRelease, 0, 0, options.releaseTag);
    const fs::path sumsFile = downloads / "colibri-SHA256SUMS.txt";
    const std::string sumsUrl = options.releaseTag.empty()
                                    ? base + "/latest/download/SHA256SUMS.txt"
                                    : base + "/download/" + options.releaseTag + "/SHA256SUMS.txt";
    std::string error;
    if (!Fetch(options, ColibriInstallStage::FindingRelease, sumsUrl, sumsFile,
               options.releaseTag, error)) {
        runtime.cancelled = Cancelled(options);
        runtime.error = runtime.cancelled ? "cancelled"
                                          : "cannot read colibri's release list: " + error;
        return false;
    }
    const std::string ending = "-" + platform.releaseSuffix;
    std::string asset, tag, expected;
    for (const auto& [name, hex] : ParseSha256Sums(ReadText(sumsFile))) {
        if (name.rfind("colibri-", 0) != 0 || name.size() <= 8 + ending.size() ||
            name.compare(name.size() - ending.size(), ending.size(), ending) != 0) {
            continue;
        }
        const std::string candidate = name.substr(8, name.size() - 8 - ending.size());
        if (!SafeName(candidate) || !SafeName(name)) continue;
        if (!options.releaseTag.empty() && candidate != options.releaseTag) continue;
        asset    = name;
        tag      = candidate;
        expected = hex;
        break;
    }
    std::error_code ec;
    fs::remove(sumsFile, ec);
    if (asset.empty()) {
        runtime.error = "colibri's release " +
                        (options.releaseTag.empty() ? std::string("(the latest)") : options.releaseTag) +
                        " has no archive for this system (" + platform.releaseSuffix + ")";
        return false;
    }
    runtime.releaseTag = tag;

    const fs::path dest = root / "runtime" / PathFromUtf8("colibri-" + tag);
    if (fs::is_regular_file(dest / "coli", ec)) {
        runtime.launcher = PathToUtf8(dest / "coli");
        return true;
    }
    const fs::path archive = downloads / PathFromUtf8(asset);
    if (!Fetch(options, ColibriInstallStage::DownloadingColibri,
               base + "/download/" + tag + "/" + asset, archive, tag, error)) {
        runtime.cancelled = Cancelled(options);
        runtime.error = runtime.cancelled ? "cancelled" : error;
        return false;
    }
    std::string sha;
    if (!Sha256Of(archive, sha, runtime.error)) return false;
    if (sha != expected) {
        fs::remove(archive, ec);
        runtime.error = asset + " does not match the release's SHA256SUMS.txt: nothing was installed";
        return false;
    }
    Report(options, ColibriInstallStage::UnpackingColibri, 0, 0, asset);
    fs::path staging = dest;
    staging += ".partial";
    if (!Unpack(archive, staging, runtime.error)) {
        fs::remove_all(staging, ec);
        return false;
    }
    fs::remove(archive, ec);
    if (!fs::is_regular_file(staging / "coli", ec)) {
        fs::remove_all(staging, ec);
        runtime.error = asset + " holds no colibri launcher (coli)";
        return false;
    }
    MarkProgramsExecutable(staging);
    fs::remove_all(dest, ec);
    fs::rename(staging, dest, ec);
    if (ec) {
        runtime.error = "cannot move colibri into " + PathToUtf8(dest) + ": " + ec.message();
        fs::remove_all(staging, ec);
        return false;
    }
    runtime.launcher          = PathToUtf8(dest / "coli");
    runtime.colibriDownloaded = true;
    return true;
}

// ===== colibri's setup =====

// Runs colibri's setup as its child, and ends it when the lease file says
// "cancel", disappears, or has not been touched for half a minute (UltraAI
// was closed while it ran): on POSIX with SIGINT, which colibri's setup
// takes as an interruption to continue from; on Windows by ending it.
// A stale lease is believed only after ten more seconds, so a computer that
// wakes from sleep is not taken for one whose UltraAI went away.
constexpr const char* kSetupWrapper =
    "import os, signal, subprocess, sys, time\n"
    "lease = sys.argv[1]\n"
    "child = subprocess.Popen([sys.executable] + sys.argv[2:])\n"
    "def stop():\n"
    "    try:\n"
    "        if os.name == 'posix':\n"
    "            child.send_signal(signal.SIGINT)\n"
    "        else:\n"
    "            child.terminate()\n"
    "        child.wait(20)\n"
    "    except subprocess.TimeoutExpired:\n"
    "        child.kill()\n"
    "        child.wait()\n"
    "    sys.exit(130)\n"
    "stale = None\n"
    "while child.poll() is None:\n"
    "    try:\n"
    "        age = time.time() - os.path.getmtime(lease)\n"
    "        with open(lease, encoding='utf-8') as f:\n"
    "            word = f.read().strip()\n"
    "    except FileNotFoundError:\n"
    "        stop()\n"
    "    except OSError:\n"
    "        word, age = '', 0.0\n"
    "    if word == 'cancel':\n"
    "        stop()\n"
    "    if age > 30:\n"
    "        stale = stale or time.time()\n"
    "        if time.time() - stale > 10:\n"
    "            stop()\n"
    "    else:\n"
    "        stale = None\n"
    "    time.sleep(0.25)\n"
    "sys.exit(child.returncode)\n";

double NowSeconds() {
    return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

json ReadState(const fs::path& path) {
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) return json();
    try {
        return json::parse(ReadText(path));
    } catch (const std::exception&) {
        return json();   // being replaced right now; read again next time
    }
}

double NumberOf(const json& object, const char* key) {
    if (!object.is_object() || !object.contains(key) || !object[key].is_number()) return 0;
    return object[key].get<double>();
}

std::string TextOf(const json& object, const char* key) {
    if (!object.is_object() || !object.contains(key) || !object[key].is_string()) return {};
    return object[key].get<std::string>();
}

void WriteLease(const fs::path& lease, const char* word) {
    std::ofstream out(lease, std::ios::binary | std::ios::trunc);
    out << word;
}

#endif // ULTRAAI_COLIBRI_HAS_INSTALL

constexpr const char* kNoInstall =
    "this build of UltraAI cannot install colibri (it needs the UltraCanvas core, UltraNet, "
    "UltraCrypt and VirtualFS): install it with its own setup, github.com/JustVugg/colibri";

} // namespace

// ===== platforms =====

ColibriInstallPlatform ColibriInstallPlatformFor(ColibriHostPlatform platform,
                                                 const std::string& machine) {
    const std::string m = Lowered(machine);
    const bool x64   = m == "x86_64" || m == "amd64" || m == "x64";
    const bool arm64 = m == "aarch64" || m == "arm64";
    switch (platform) {
        case ColibriHostPlatform::Unix:
            if (x64) return PlatformOf("linux-x86_64.tar.gz", kLinuxX64);
            if (arm64) return PlatformOf("linux-aarch64.tar.gz", kLinuxArm64);
            break;
        case ColibriHostPlatform::MacOS:
            if (arm64) return PlatformOf("macos-arm64.tar.gz", kMacArm64);
            break;
        case ColibriHostPlatform::Windows:
            if (x64) return PlatformOf("windows-x86_64.zip", kWindowsX64);
            break;
    }
    return {};
}

ColibriInstallPlatform ColibriInstallPlatformHere() {
#if defined(__x86_64__) || defined(_M_X64) || defined(_M_AMD64)
    const char* machine = "x86_64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    const char* machine = "aarch64";
#else
    const char* machine = "";
#endif
#if defined(_WIN32)
    return ColibriInstallPlatformFor(ColibriHostPlatform::Windows, machine);
#elif defined(__APPLE__)
    return ColibriInstallPlatformFor(ColibriHostPlatform::MacOS, machine);
#elif defined(__linux__) && !defined(__ANDROID__)
    return ColibriInstallPlatformFor(ColibriHostPlatform::Unix, machine);
#else
    (void)machine;
    return {};
#endif
}

const char* ColibriPortablePythonVersion() {
    return kPythonVersion;
}

bool ColibriCanInstall() {
#ifdef ULTRAAI_COLIBRI_HAS_INSTALL
    return true;
#else
    return false;
#endif
}

// ===== the catalogue =====

bool ParseColibriModelList(const std::string& jsonText, std::vector<ColibriModelChoice>& out,
                           std::string* outError) {
    out.clear();
    json doc;
    try {
        doc = json::parse(jsonText);
    } catch (const std::exception& e) {
        if (outError) *outError = std::string("colibri's model list is not JSON: ") + e.what();
        return false;
    }
    if (!doc.is_array()) {
        if (outError) *outError = "colibri's model list is not a list";
        return false;
    }
    const auto text = [](const json& row, const char* key) {
        return row.contains(key) && row[key].is_string() ? row[key].get<std::string>()
                                                         : std::string();
    };
    const auto number = [](const json& row, const char* key) {
        return row.contains(key) && row[key].is_number() ? row[key].get<double>() : 0.0;
    };
    const auto flag = [](const json& row, const char* key) {
        return row.contains(key) && row[key].is_boolean() && row[key].get<bool>();
    };
    for (const json& row : doc) {
        if (!row.is_object()) continue;
        ColibriModelChoice choice;
        choice.id = text(row, "id");
        if (choice.id.empty()) continue;
        choice.name        = text(row, "name");
        choice.family      = text(row, "family");
        choice.kind        = text(row, "kind");
        choice.downloadGb  = number(row, "download_gb");
        choice.ramMinGb    = number(row, "ram_min_gb");
        choice.ramGoodGb   = number(row, "ram_good_gb");
        choice.fits        = flag(row, "fits");
        choice.recommended = flag(row, "recommended");
        choice.status      = text(row, "status");
        choice.reason      = text(row, "reason");
        choice.summary     = text(row, "summary");
        choice.licenseNote = text(row, "license_note");
        if (row.contains("estimate") && row["estimate"].is_object()) {
            choice.tokensPerSecond = number(row["estimate"], "tok_s");
        }
        if (choice.name.empty()) choice.name = choice.id;
        out.push_back(std::move(choice));
    }
    return true;
}

// ===== the steps =====

ColibriRuntime InstallColibriRuntime(const ColibriInstallOptions& options) {
    ColibriRuntime runtime;
#ifdef ULTRAAI_COLIBRI_HAS_INSTALL
    const std::string home = HomeOf(options);
    if (home.empty()) {
        runtime.error = "no folder for colibri's setup (no home folder)";
        return runtime;
    }
    const ColibriInstallPlatform platform = PlatformFor(options);

    // The launcher a finished or interrupted setup already names is used as
    // it is, unless a release is asked for.
    if (options.releaseTag.empty()) {
        ColibriSetup setup;
        std::error_code ec;
        if (ReadColibriSetup(setup, nullptr, home) && !setup.launcher.empty() &&
            fs::is_regular_file(PathFromUtf8(setup.launcher), ec)) {
            runtime.launcher = setup.launcher;
        }
    }
    if (runtime.launcher.empty() && !platform.supported) {
        runtime.error = "colibri publishes no prebuilt release for this system: build it from "
                        "its source (github.com/JustVugg/colibri, \"Build from source\")";
        return runtime;
    }

    // Python.
    Report(options, ColibriInstallStage::FindingPython);
    std::string tried;
    if (!FindPython(home, options.python, runtime.python, runtime.pythonVersion, tried)) {
        if (!options.python.empty()) {
            runtime.error = options.python + " is not a Python 3.10 or newer (" + tried + ")";
            return runtime;
        }
        if (!platform.supported) {
            runtime.error = "colibri needs Python 3.10 or newer, and none was found (tried " +
                            tried + "): install it from python.org";
            return runtime;
        }
        std::string error;
        if (!InstallPython(options, home, platform, error)) {
            runtime.cancelled = Cancelled(options);
            runtime.error = runtime.cancelled ? "cancelled" : error;
            return runtime;
        }
        const std::vector<std::string> managed = {ColibriManagedPythonPath(home)};
        runtime.pythonVersion = VersionOf(managed);
        if (!PythonVersionUsable(runtime.pythonVersion)) {
            runtime.error = "the Python installed in " + PathToUtf8(PathFromUtf8(home) / "python") +
                            " does not start";
            return runtime;
        }
        runtime.python           = managed;
        runtime.pythonDownloaded = true;
    }
    if (Cancelled(options)) {
        runtime.cancelled = true;
        runtime.error     = "cancelled";
        return runtime;
    }

    // colibri.
    if (runtime.launcher.empty() && !InstallRelease(options, home, platform, runtime)) {
        return runtime;
    }
    runtime.ok = true;
#else
    (void)options;
    runtime.error = kNoInstall;
#endif
    return runtime;
}

ColibriModelList ListColibriModels(const ColibriRuntime& runtime,
                                   const ColibriInstallOptions& options) {
    ColibriModelList list;
#ifdef ULTRAAI_COLIBRI_HAS_INSTALL
    if (!runtime.ok || runtime.python.empty() || runtime.launcher.empty()) {
        list.error = "colibri is not installed yet";
        return list;
    }
    Report(options, ColibriInstallStage::ListingModels);
    std::vector<std::string> argv = runtime.python;
    argv.insert(argv.end(), {runtime.launcher, "setup", "--list", "--json"});
    if (!options.modelsFolder.empty()) argv.insert(argv.end(), {"--dir", options.modelsFolder});
    const UltraCanvas::ProcessOutput run = UltraCanvas::RunProcessCaptured(
        argv, {}, colibri_detail::LauncherEnvironment(HomeOf(options)));
    if (Cancelled(options)) {
        list.cancelled = true;
        list.error     = "cancelled";
        return list;
    }
    if (!run.Succeeded()) {
        const std::string said = colibri_detail::CleanTail(run.standardError, 5);
        list.error = run.started ? "colibri could not list its models" +
                                       (said.empty() ? std::string() : ": " + said)
                                 : "cannot run " + runtime.python.front() + ": " + run.error;
        return list;
    }
    const std::string output(run.standardOutput.begin(), run.standardOutput.end());
    if (!ParseColibriModelList(output, list.models, &list.error)) return list;
    list.ok = true;
#else
    (void)runtime;
    (void)options;
    list.error = kNoInstall;
#endif
    return list;
}

ColibriSetupRun RunColibriSetup(const ColibriRuntime& runtime, const std::string& modelId,
                                const ColibriInstallOptions& options) {
    ColibriSetupRun result;
#ifdef ULTRAAI_COLIBRI_HAS_INSTALL
    if (!runtime.ok || runtime.python.empty() || runtime.launcher.empty()) {
        result.error = "colibri is not installed yet";
        return result;
    }
    if (modelId.empty() || modelId.front() == '-') {
        result.error = "no model chosen";
        return result;
    }
    const std::string home = HomeOf(options);
    const fs::path root    = PathFromUtf8(home);
    const fs::path state   = root / "install-state.json";
    std::error_code ec;
    fs::create_directories(root / "downloads", ec);

    // colibri's setup writes its state at least once a second while it
    // runs; one that wrote a moment ago is still running.
    const json before = ReadState(state);
    const std::string phaseBefore = TextOf(before, "phase");
    if ((phaseBefore == "starting" || phaseBefore == "download") &&
        NowSeconds() - NumberOf(before, "updated") < 15) {
        result.error = "colibri's setup is already running (process " +
                       std::to_string(static_cast<int64_t>(NumberOf(before, "pid"))) +
                       "): wait for it, or stop it, and try again";
        return result;
    }

    const fs::path lease = root / "downloads" / "ultraai-setup.lease";
    WriteLease(lease, "run");
    std::vector<std::string> argv = runtime.python;
    argv.insert(argv.end(), {"-I", "-c", kSetupWrapper, PathToUtf8(lease), runtime.launcher,
                             "setup", "--json", "--no-start", "--no-browser", "--model", modelId});
    if (!options.modelsFolder.empty()) argv.insert(argv.end(), {"--dir", options.modelsFolder});
    std::vector<std::pair<std::string, std::string>> environment =
        colibri_detail::LauncherEnvironment(home);
    environment.emplace_back("PYTHONUNBUFFERED", "1");

    const double started = NowSeconds();
    Report(options, ColibriInstallStage::Preparing, 0, 0, modelId);
    std::atomic<bool> finished{false};
    UltraCanvas::ProcessOutput run;
    std::thread runner([&] {
        run = UltraCanvas::RunProcessCaptured(argv, {}, environment);
        finished = true;
    });
    bool cancelSent  = false;
    double lastTouch = started;
    double lastSeen  = 0;
    while (!finished) {
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        const double now = NowSeconds();
        if (Cancelled(options) && !cancelSent) {
            WriteLease(lease, "cancel");
            cancelSent = true;
        } else if (!cancelSent && now - lastTouch >= 1.0) {
            fs::last_write_time(lease, fs::file_time_type::clock::now(), ec);
            if (ec) WriteLease(lease, "run");
            lastTouch = now;
        }
        // Only what this run wrote: a state from an earlier one is older.
        const json current = ReadState(state);
        const double updated = NumberOf(current, "updated");
        if (updated + 1.0 < started || updated == lastSeen) continue;
        lastSeen = updated;
        const std::string phase = TextOf(current, "phase");
        ColibriInstallProgress progress;
        progress.item = modelId;
        if (phase == "download") {
            progress.stage = ColibriInstallStage::DownloadingModel;
            progress.done  = static_cast<uint64_t>(std::max(0.0, NumberOf(current, "done")));
            progress.total = static_cast<uint64_t>(std::max(0.0, NumberOf(current, "total")));
            progress.bytesPerSecond = NumberOf(current, "rate");
            if (current.contains("eta_seconds") && current["eta_seconds"].is_number()) {
                progress.secondsLeft = static_cast<int64_t>(current["eta_seconds"].get<double>());
            }
            const std::string file = TextOf(current, "file");
            if (!file.empty()) progress.item = file;
        } else if (phase == "ready") {
            progress.stage = ColibriInstallStage::Finishing;
        } else if (phase == "starting") {
            progress.stage = ColibriInstallStage::Preparing;
        } else {
            continue;
        }
        if (options.onProgress) options.onProgress(progress);
    }
    runner.join();
    fs::remove(lease, ec);

    if (cancelSent) {
        result.cancelled = true;
        result.error     = "cancelled";
        return result;
    }
    if (!run.started) {
        result.error = "cannot run " + runtime.python.front() + ": " + run.error;
        return result;
    }
    if (run.exitCode != 0) {
        // colibri's own reason, from its state or what it printed.
        const json after = ReadState(state);
        std::string reason = TextOf(after, "phase") == "error" &&
                                     NumberOf(after, "updated") + 1.0 >= started
                                 ? TextOf(after, "message")
                                 : std::string();
        if (reason.empty()) reason = colibri_detail::CleanTail(run.standardError, 6);
        result.error = "colibri's setup stopped" + (reason.empty() ? std::string() : ": " + reason);
        return result;
    }
    std::string why;
    if (!ReadColibriSetup(result.setup, &why, home)) {
        result.error = "colibri's setup ended, but " + why;
        return result;
    }
    if (!result.setup.ready) {
        result.error = "colibri's setup ended with status \"" + result.setup.status + "\"";
        return result;
    }
    result.ok = true;
#else
    (void)runtime;
    (void)modelId;
    (void)options;
    result.error = kNoInstall;
#endif
    return result;
}

} // namespace UltraAI

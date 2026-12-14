// UltraAI/tests/test_colibri_install.cpp
// Installing colibri (UltraAIColibri.h, "installing colibri"), offline:
// which release and portable Python each system gets; colibri's model list
// parsed; the release found in a SHA256SUMS.txt, downloaded (through an
// injected fetch that copies local files), checked and unpacked, and not
// fetched again; a file that does not match refused; the portable Python
// downloaded, checked and unpacked where no Python is found, and the
// launcher run with it afterwards; colibri's setup run with its progress
// read from install-state.json, its error reported, a cancel that stops
// it, and a second setup refused while one runs. A fake `coli` (Python)
// stands in for colibri's launcher.
//
// The steps that run a program need a Python 3.10+ on the computer: without
// one they are skipped and say so. The portable Python's own test fakes the
// Python with a shell script, so it runs on POSIX only.

#include "UltraAIColibri.h"
#include "UltraAI.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"          // RunProcessCaptured
#include "UltraCrypt/UltraCryptCore.h"
#include "VirtualFS/VirtualFS.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace UltraAI;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;
using nlohmann::json;
namespace fs = std::filesystem;

namespace {

#define EXPECT_TRUE(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " #cond " at " << __FILE__ << ":" \
                  << __LINE__ << std::endl; std::abort(); } \
} while (0)

#define EXPECT_EQ(a, b) do { \
    if (!((a) == (b))) { std::cerr << "FAIL: " #a " == " #b " at " \
                  << __FILE__ << ":" << __LINE__ << " (got \"" << (a) \
                  << "\")" << std::endl; std::abort(); } \
} while (0)

bool Contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

struct TempDir {
    fs::path folder;
    explicit TempDir(const std::string& name) {
        folder = fs::temp_directory_path() /
                 ("ultraai-colibri-install-" + name + "-" +
                  std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(folder);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(folder, ec);
    }
    std::string Path() const { return PathToUtf8(folder); }
};

void WriteFile(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
}

std::string ReadFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

std::string Sha256(const fs::path& path) {
    std::vector<uint8_t> digest;
    const UltraCryptResult r = UltraCrypt_HashFile(UltraCryptHashAlgorithm::SHA256,
                                                   PathToUtf8(path), digest);
    EXPECT_TRUE(r.success);
    std::string hex = UltraCrypt_ToHex(digest);
    std::transform(hex.begin(), hex.end(), hex.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return hex;
}

// An archive of `sources` (files, or folders taken in whole under their
// own name); false where this build cannot write archives.
bool MakeArchive(const fs::path& archive, const std::vector<fs::path>& sources) {
    VirtualFS::VirtualFSManager& vfs = VirtualFS::VirtualFSManager::Instance();
    if (!vfs.IsInitialized()) vfs.Initialize();
    std::vector<std::string> paths;
    for (const fs::path& p : sources) paths.push_back(PathToUtf8(p));
    fs::create_directories(archive.parent_path());
    return VirtualFS::VirtualFS_CreateArchive(PathToUtf8(archive), paths) ==
           VirtualFS::VirtualFSResult::Ok;
}

// A fetch that copies local files for the URLs it knows, and notes every
// URL it was asked for.
struct FakeFetch {
    std::map<std::string, fs::path> files;
    std::shared_ptr<std::vector<std::string>> asked = std::make_shared<std::vector<std::string>>();

    ColibriFetch Make() const {
        return [files = files, asked = asked](
                   const std::string& url, const std::string& dest,
                   const std::function<bool(uint64_t, uint64_t)>& onProgress,
                   std::string& error) {
            asked->push_back(url);
            auto it = files.find(url);
            if (it == files.end()) {
                error = "HTTP 404";
                return false;
            }
            const uint64_t size = fs::file_size(it->second);
            if (onProgress && !onProgress(size / 2, size)) {
                error = "cancelled";
                return false;
            }
            std::error_code ec;
            fs::copy_file(it->second, PathFromUtf8(dest), fs::copy_options::overwrite_existing, ec);
            if (ec) {
                error = ec.message();
                return false;
            }
            if (onProgress) onProgress(size, size);
            return true;
        };
    }
};

// The system's Python 3.10+ (its full path), or "" when there is none.
std::string SystemPython() {
#if defined(_WIN32)
    const std::vector<std::vector<std::string>> candidates = {{"py", "-3"}, {"python"}, {"python3"}};
#else
    const std::vector<std::vector<std::string>> candidates = {{"python3"}, {"python"}};
#endif
    for (std::vector<std::string> argv : candidates) {
        argv.insert(argv.end(), {"-c", "import sys; print(sys.executable if sys.version_info >= "
                                       "(3, 10) else '')"});
        const UltraCanvas::ProcessOutput run = UltraCanvas::RunProcessCaptured(argv, {});
        if (!run.Succeeded()) continue;
        std::string path(run.standardOutput.begin(), run.standardOutput.end());
        while (!path.empty() && std::isspace(static_cast<unsigned char>(path.back()))) path.pop_back();
        if (!path.empty()) return path;
    }
    return {};
}

// A stand-in for colibri's `coli`: `setup --list --json` lists two models;
// `setup --json ...` writes install-state.json as colibri's setup does,
// then setup.json, and prints its result. Model "broken" fails as colibri
// does, "slow" downloads for a minute (to be cancelled).
const char* kFakeLauncher = R"PY(import json, os, sys, time
here = os.path.dirname(os.path.abspath(__file__))
home = os.environ['COLI_SETUP_HOME']
args = sys.argv[1:]
with open(os.path.join(here, 'calls.txt'), 'a') as f:
    f.write(' '.join(args) + '|' + os.path.basename(sys.executable) + '\n')

def state(phase, **fields):
    data = dict(phase=phase, pid=os.getpid(), updated=time.time(), **fields)
    tmp = os.path.join(home, 'install-state.json.tmp')
    with open(tmp, 'w') as f:
        json.dump(data, f)
    os.replace(tmp, os.path.join(home, 'install-state.json'))

if args[:1] == ['setup'] and '--list' in args:
    print(json.dumps([
        {'id': 'tiny-4b', 'name': 'Tiny 4B', 'family': 'qwen36', 'kind': 'text',
         'download_gb': 1.21, 'ram_min_gb': 3, 'ram_good_gb': 4, 'fits': True,
         'recommended': True, 'status': 'good', 'reason': 'fits in RAM',
         'summary': 'a small model', 'license_note': 'Apache 2.0',
         'estimate': {'tok_s': 9.7, 'backend': 'cpu'}},
        {'id': 'huge', 'name': 'Huge', 'family': 'glm', 'kind': 'text',
         'download_gb': 419.3, 'ram_min_gb': 16, 'ram_good_gb': 64, 'fits': False,
         'recommended': False, 'status': 'needs-ram', 'reason': 'needs 16 GB',
         'summary': '', 'license_note': '', 'estimate': None},
    ]))
    sys.exit(0)

if args[:1] == ['setup']:
    model = args[args.index('--model') + 1]
    state('starting')
    if model == 'broken':
        state('error', message='not enough disk space')
        print('setup stopped: not enough disk space', file=sys.stderr)
        sys.exit(1)
    steps, pause = (300, 0.2) if model == 'slow' else (3, 0.6)
    for i in range(steps):
        time.sleep(pause)
        state('download', model=model, file='weights.gguf', done=(i + 1) * 1000,
              total=steps * 1000, rate=2500.0, eta_seconds=2.0,
              model_dir=os.path.join(home, 'models', model))
    cfg = {'version': 1, 'status': 'ready',
           'model': {'id': model, 'name': 'Test ' + model, 'repo': 'x/y', 'revision': None},
           'model_dir': os.path.join(home, 'models', model), 'family': 'qwen36',
           'launcher': os.path.abspath(__file__), 'engine': os.path.join(here, 'qwen36'),
           'backend': 'cpu', 'env': {}, 'args': [], 'ctx': 0,
           'host': '127.0.0.1', 'port': 8123}
    with open(os.path.join(home, 'setup.json'), 'w') as f:
        json.dump(cfg, f)
    state('ready', model=model)
    print(json.dumps({'config': cfg, 'config_path': os.path.join(home, 'setup.json')}))
    sys.exit(0)

print(json.dumps({'state': 'loading'}))
)PY";

std::vector<std::string> ReadCalls(const fs::path& folder) {
    std::ifstream in(folder / "calls.txt");
    std::vector<std::string> lines;
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    return lines;
}

// A release for the test "system" (suffix test-x86_64.zip): its archive,
// holding the fake `coli` and an engine, and its SHA256SUMS.txt.
struct FakeRelease {
    fs::path archive;
    fs::path sums;
    bool ok = false;

    FakeRelease(const TempDir& temp, const std::string& tag, bool tamper = false) {
        const fs::path stage = temp.folder / PathFromUtf8("stage-" + tag);
        WriteFile(stage / "coli", kFakeLauncher);
        WriteFile(stage / "qwen36", "#!/bin/sh\necho engine\n");
        WriteFile(stage / "LICENSE", "Apache-2.0");
        const std::string name = "colibri-" + tag + "-test-x86_64.zip";
        archive = temp.folder / "src" / PathFromUtf8(name);
        ok = MakeArchive(archive, {stage / "coli", stage / "qwen36", stage / "LICENSE"});
        if (!ok) return;
        const std::string sha = tamper ? std::string(64, '0') : Sha256(archive);
        sums = temp.folder / "src" / PathFromUtf8("SHA256SUMS-" + tag + ".txt");
        WriteFile(sums, sha + "  " + name + "\n" + std::string(64, 'a') + "  colibri-" + tag +
                            "-other-arm64.tar.gz\n");
    }
};

ColibriInstallPlatform TestPlatform() {
    ColibriInstallPlatform p;
    p.supported     = true;
    p.releaseSuffix = "test-x86_64.zip";
    p.pythonUrl     = "test://python.zip";
    p.pythonAsset   = "python-test.zip";
    p.pythonSha256  = std::string(64, '0');
    return p;
}

// ===== tests =====

void TestPlatforms() {
    const ColibriInstallPlatform linux64 = ColibriInstallPlatformFor(ColibriHostPlatform::Unix, "x86_64");
    EXPECT_TRUE(linux64.supported);
    EXPECT_EQ(linux64.releaseSuffix, std::string("linux-x86_64.tar.gz"));
    EXPECT_EQ(linux64.pythonAsset,
              std::string("cpython-3.13.18+20261211-x86_64-unknown-linux-gnu-install_only_stripped.tar.gz"));
    EXPECT_EQ(linux64.pythonUrl,
              std::string("https://github.com/astral-sh/python-build-standalone/releases/download/"
                          "20261211/cpython-3.13.18%2B20261211-x86_64-unknown-linux-gnu-"
                          "install_only_stripped.tar.gz"));
    EXPECT_EQ(linux64.pythonSha256.size(), size_t(64));
    EXPECT_EQ(ColibriInstallPlatformFor(ColibriHostPlatform::Unix, "arm64").releaseSuffix,
              std::string("linux-aarch64.tar.gz"));
    EXPECT_EQ(ColibriInstallPlatformFor(ColibriHostPlatform::MacOS, "arm64").releaseSuffix,
              std::string("macos-arm64.tar.gz"));
    EXPECT_TRUE(Contains(ColibriInstallPlatformFor(ColibriHostPlatform::MacOS, "arm64").pythonAsset,
                         "aarch64-apple-darwin"));
    EXPECT_EQ(ColibriInstallPlatformFor(ColibriHostPlatform::Windows, "AMD64").releaseSuffix,
              std::string("windows-x86_64.zip"));
    EXPECT_TRUE(Contains(ColibriInstallPlatformFor(ColibriHostPlatform::Windows, "x64").pythonAsset,
                         "x86_64-pc-windows-msvc"));
    // No prebuilt colibri: macOS on Intel, Windows on ARM.
    EXPECT_TRUE(!ColibriInstallPlatformFor(ColibriHostPlatform::MacOS, "x86_64").supported);
    EXPECT_TRUE(!ColibriInstallPlatformFor(ColibriHostPlatform::Windows, "arm64").supported);
    EXPECT_TRUE(!ColibriInstallPlatformFor(ColibriHostPlatform::Unix, "riscv64").supported);
    EXPECT_EQ(std::string(ColibriPortablePythonVersion()), std::string("3.13.18"));

    const std::string managed = ColibriManagedPythonPath("/srv/colibri");
#if defined(_WIN32)
    EXPECT_EQ(PathFromUtf8(managed), PathFromUtf8("/srv/colibri") / "python" / "python.exe");
#else
    EXPECT_EQ(managed, std::string("/srv/colibri/python/bin/python3"));
#endif
}

void TestParseModelList() {
    const std::string text = R"([
      {"id": "bonsai-4b", "name": "Ternary-Bonsai-2-4B Q2_0", "family": "qwen36", "kind": "text",
       "download_gb": 1.21, "ram_min_gb": 3, "ram_good_gb": 4, "fits": true,
       "recommended": false, "status": "good", "reason": "fits", "summary": "small",
       "license_note": "Apache 2.0", "estimate": {"tier": "ram", "tok_s": 9.7}},
      {"id": "qwen-image", "kind": "image", "download_gb": 32.5, "fits": true, "estimate": null},
      {"name": "no id"},
      "not an object"
    ])";
    std::vector<ColibriModelChoice> models;
    std::string error;
    EXPECT_TRUE(ParseColibriModelList(text, models, &error));
    EXPECT_EQ(models.size(), size_t(2));
    EXPECT_EQ(models[0].id, std::string("bonsai-4b"));
    EXPECT_EQ(models[0].name, std::string("Ternary-Bonsai-2-4B Q2_0"));
    EXPECT_TRUE(models[0].fits);
    EXPECT_TRUE(!models[0].recommended);
    EXPECT_TRUE(models[0].downloadGb > 1.2 && models[0].downloadGb < 1.22);
    EXPECT_TRUE(models[0].tokensPerSecond > 9.6 && models[0].tokensPerSecond < 9.8);
    EXPECT_EQ(models[0].licenseNote, std::string("Apache 2.0"));
    EXPECT_EQ(models[1].kind, std::string("image"));
    EXPECT_EQ(models[1].name, std::string("qwen-image"));   // no name: its id
    EXPECT_TRUE(models[1].tokensPerSecond == 0);

    EXPECT_TRUE(!ParseColibriModelList("{\"id\": 1}", models, &error));
    EXPECT_TRUE(Contains(error, "not a list"));
    EXPECT_TRUE(!ParseColibriModelList("setup stopped", models, &error));
}

// Release: found, fetched, checked, unpacked; not fetched again; a pinned
// tag; a file that does not match, and a release without this system.
void TestRelease(const std::string& python) {
    TempDir temp("release");
    FakeRelease release(temp, "v9.9.9");
    if (!release.ok) {
        std::cout << "SKIP release: this build cannot write archives\n";
        return;
    }
    const std::string base = "https://releases.test/colibri/releases";
    FakeFetch fetch;
    fetch.files[base + "/latest/download/SHA256SUMS.txt"] = release.sums;
    fetch.files[base + "/download/v9.9.9/SHA256SUMS.txt"] = release.sums;
    fetch.files[base + "/download/v9.9.9/colibri-v9.9.9-test-x86_64.zip"] = release.archive;

    ColibriInstallOptions options;
    options.setupHome   = PathToUtf8(temp.folder / "home");
    options.python      = python;
    options.platform    = TestPlatform();
    options.releasesUrl = base + "/";   // a trailing '/' is taken off
    options.fetch       = fetch.Make();
    std::vector<ColibriInstallStage> stages;
    options.onProgress = [&](const ColibriInstallProgress& p) { stages.push_back(p.stage); };

    ColibriRuntime runtime = InstallColibriRuntime(options);
    EXPECT_TRUE(runtime.ok);
    EXPECT_TRUE(runtime.error.empty());
    EXPECT_EQ(runtime.releaseTag, std::string("v9.9.9"));
    EXPECT_TRUE(runtime.colibriDownloaded);
    EXPECT_TRUE(!runtime.pythonDownloaded);
    EXPECT_EQ(runtime.python.size(), size_t(1));
    EXPECT_EQ(runtime.python.front(), python);
    const fs::path dest = temp.folder / "home" / "runtime" / "colibri-v9.9.9";
    EXPECT_EQ(PathFromUtf8(runtime.launcher), dest / "coli");
    EXPECT_TRUE(fs::is_regular_file(dest / "qwen36"));
#if !defined(_WIN32)
    // The engine is a program: executable, as colibri's unpacking leaves it.
    EXPECT_TRUE((fs::status(dest / "qwen36").permissions() & fs::perms::owner_exec) != fs::perms::none);
#endif
    EXPECT_TRUE(!fs::exists(temp.folder / "home" / "runtime" / "colibri-v9.9.9.partial"));
    // Nothing left in downloads.
    EXPECT_TRUE(fs::is_empty(temp.folder / "home" / "downloads"));
    EXPECT_EQ(fetch.asked->size(), size_t(2));
    EXPECT_EQ((*fetch.asked)[0], base + "/latest/download/SHA256SUMS.txt");
    EXPECT_EQ((*fetch.asked)[1], base + "/download/v9.9.9/colibri-v9.9.9-test-x86_64.zip");
    EXPECT_TRUE(std::find(stages.begin(), stages.end(), ColibriInstallStage::DownloadingColibri) !=
                stages.end());
    EXPECT_TRUE(std::find(stages.begin(), stages.end(), ColibriInstallStage::UnpackingColibri) !=
                stages.end());

    // Again: the release is there, so only its list is read.
    fetch.asked->clear();
    runtime = InstallColibriRuntime(options);
    EXPECT_TRUE(runtime.ok);
    EXPECT_TRUE(!runtime.colibriDownloaded);
    EXPECT_EQ(fetch.asked->size(), size_t(1));

    // A pinned tag reads that release's list.
    fetch.asked->clear();
    options.releaseTag = "v9.9.9";
    runtime = InstallColibriRuntime(options);
    EXPECT_TRUE(runtime.ok);
    EXPECT_EQ(fetch.asked->front(), base + "/download/v9.9.9/SHA256SUMS.txt");
    // ... and refuses one that is not a tag.
    options.releaseTag = "../v9";
    runtime = InstallColibriRuntime(options);
    EXPECT_TRUE(!runtime.ok);
    options.releaseTag.clear();

    // A file that does not match its SHA-256 is refused, and nothing stays.
    TempDir other("tamper");
    FakeRelease tampered(other, "v9.9.8", /*tamper=*/true);
    FakeFetch fetch2;
    fetch2.files[base + "/latest/download/SHA256SUMS.txt"] = tampered.sums;
    fetch2.files[base + "/download/v9.9.8/colibri-v9.9.8-test-x86_64.zip"] = tampered.archive;
    options.setupHome = PathToUtf8(other.folder / "home");
    options.fetch     = fetch2.Make();
    runtime = InstallColibriRuntime(options);
    EXPECT_TRUE(!runtime.ok);
    EXPECT_TRUE(Contains(runtime.error, "SHA256SUMS"));
    EXPECT_TRUE(!fs::exists(other.folder / "home" / "runtime" / "colibri-v9.9.8"));
    EXPECT_TRUE(fs::is_empty(other.folder / "home" / "downloads"));

    // A release without this system's archive.
    ColibriInstallPlatform arm = TestPlatform();
    arm.releaseSuffix = "test-riscv.zip";
    options.platform  = arm;
    runtime = InstallColibriRuntime(options);
    EXPECT_TRUE(!runtime.ok);
    EXPECT_TRUE(Contains(runtime.error, "no archive for this system"));

    // No release list: the error says so.
    options.platform = TestPlatform();
    options.fetch    = FakeFetch().Make();
    runtime = InstallColibriRuntime(options);
    EXPECT_TRUE(!runtime.ok);
    EXPECT_TRUE(Contains(runtime.error, "release list"));

    // Cancelled before anything is fetched.
    options.fetch  = fetch.Make();
    options.setupHome = PathToUtf8(temp.folder / "home2");
    options.cancel = std::make_shared<std::atomic<bool>>(true);
    runtime = InstallColibriRuntime(options);
    EXPECT_TRUE(!runtime.ok);
    EXPECT_TRUE(runtime.cancelled);
}

// A setup that names its launcher: that one is used, nothing is fetched.
void TestExistingLauncher(const std::string& python) {
    TempDir temp("existing");
    WriteFile(temp.folder / "coli", kFakeLauncher);
    json setup = {{"version", 1}, {"status", "ready"}, {"model", {{"id", "m"}, {"name", "M"}}},
                  {"model_dir", "/m"}, {"family", "qwen36"},
                  {"launcher", PathToUtf8(temp.folder / "coli")}, {"backend", "cpu"},
                  {"host", "127.0.0.1"}, {"port", 8123}};
    WriteFile(temp.folder / "setup.json", setup.dump());
    FakeFetch fetch;
    ColibriInstallOptions options;
    options.setupHome = temp.Path();
    options.python    = python;
    options.platform  = TestPlatform();
    options.fetch     = fetch.Make();
    const ColibriRuntime runtime = InstallColibriRuntime(options);
    EXPECT_TRUE(runtime.ok);
    EXPECT_EQ(PathFromUtf8(runtime.launcher), temp.folder / "coli");
    EXPECT_TRUE(runtime.releaseTag.empty());
    EXPECT_TRUE(fetch.asked->empty());

    // ... even on a system colibri publishes nothing for.
    ColibriInstallPlatform none;
    options.platform = none;
    EXPECT_TRUE(InstallColibriRuntime(options).ok);
    fs::remove(temp.folder / "setup.json");
    const ColibriRuntime refused = InstallColibriRuntime(options);
    EXPECT_TRUE(!refused.ok);
    EXPECT_TRUE(Contains(refused.error, "no prebuilt release"));
}

// The models, and colibri's setup: progress, the result, an error, a
// cancel, and a second setup refused while one runs.
void TestListAndSetup(const std::string& python) {
    TempDir temp("setup");
    WriteFile(temp.folder / "launcher" / "coli", kFakeLauncher);
    ColibriRuntime runtime;
    runtime.ok       = true;
    runtime.python   = {python};
    runtime.launcher = PathToUtf8(temp.folder / "launcher" / "coli");
    ColibriInstallOptions options;
    options.setupHome    = PathToUtf8(temp.folder / "home");
    options.modelsFolder = PathToUtf8(temp.folder / "models");
    fs::create_directories(temp.folder / "home");

    const ColibriModelList list = ListColibriModels(runtime, options);
    EXPECT_TRUE(list.ok);
    EXPECT_EQ(list.models.size(), size_t(2));
    EXPECT_EQ(list.models[0].id, std::string("tiny-4b"));
    EXPECT_TRUE(list.models[0].recommended);
    EXPECT_TRUE(!list.models[1].fits);
    std::vector<std::string> calls = ReadCalls(temp.folder / "launcher");
    EXPECT_EQ(calls.size(), size_t(1));
    EXPECT_TRUE(Contains(calls[0], "setup --list --json --dir " + options.modelsFolder));

    // A setup: progress from install-state.json, then setup.json.
    std::vector<ColibriInstallProgress> seen;
    options.onProgress = [&](const ColibriInstallProgress& p) { seen.push_back(p); };
    ColibriSetupRun run = RunColibriSetup(runtime, "tiny-4b", options);
    EXPECT_TRUE(run.ok);
    EXPECT_TRUE(run.error.empty());
    EXPECT_TRUE(run.setup.ready);
    EXPECT_EQ(run.setup.modelCatalogueId, std::string("tiny-4b"));
    EXPECT_EQ(run.setup.port, 8123);
    calls = ReadCalls(temp.folder / "launcher");
    EXPECT_EQ(calls.size(), size_t(2));
    EXPECT_TRUE(Contains(calls[1], "setup --json --no-start --no-browser --model tiny-4b --dir " +
                                       options.modelsFolder));
    bool sawDownload = false;
    for (const ColibriInstallProgress& p : seen) {
        if (p.stage != ColibriInstallStage::DownloadingModel) continue;
        sawDownload = true;
        EXPECT_EQ(p.total, uint64_t(3000));
        EXPECT_TRUE(p.done >= 1000 && p.done <= 3000);
        EXPECT_TRUE(p.bytesPerSecond > 2499 && p.bytesPerSecond < 2501);
        EXPECT_EQ(p.secondsLeft, int64_t(2));
        EXPECT_EQ(p.item, std::string("weights.gguf"));
    }
    EXPECT_TRUE(sawDownload);
    EXPECT_TRUE(seen.front().stage == ColibriInstallStage::Preparing);
    // The lease file is gone with the run.
    EXPECT_TRUE(!fs::exists(temp.folder / "home" / "downloads" / "ultraai-setup.lease"));

    // colibri's own reason when its setup stops.
    run = RunColibriSetup(runtime, "broken", options);
    EXPECT_TRUE(!run.ok);
    EXPECT_TRUE(!run.cancelled);
    EXPECT_TRUE(Contains(run.error, "not enough disk space"));

    // A model id that would be an option is refused.
    run = RunColibriSetup(runtime, "--all", options);
    EXPECT_TRUE(!run.ok);

    // Cancel: the setup stops within seconds.
    options.cancel = std::make_shared<std::atomic<bool>>(false);
    auto cancel = options.cancel;
    options.onProgress = [cancel](const ColibriInstallProgress& p) {
        if (p.stage == ColibriInstallStage::DownloadingModel) cancel->store(true);
    };
    const auto begin = std::chrono::steady_clock::now();
    run = RunColibriSetup(runtime, "slow", options);
    const auto took = std::chrono::steady_clock::now() - begin;
    EXPECT_TRUE(!run.ok);
    EXPECT_TRUE(run.cancelled);
    EXPECT_TRUE(took < std::chrono::seconds(30));

    // A setup that wrote its state a moment ago is running: another is refused.
    const json running = {{"phase", "download"},
                          {"pid", 4242},
                          {"updated", std::chrono::duration<double>(
                                          std::chrono::system_clock::now().time_since_epoch())
                                          .count()}};
    WriteFile(temp.folder / "home" / "install-state.json", running.dump());
    options.cancel.reset();
    options.onProgress = nullptr;
    run = RunColibriSetup(runtime, "tiny-4b", options);
    EXPECT_TRUE(!run.ok);
    EXPECT_TRUE(Contains(run.error, "already running (process 4242)"));
}

#if !defined(_WIN32)
// Where no Python is found, the portable one is downloaded, checked,
// unpacked into <setupHome>/python, and colibri's launcher runs with it
// afterwards. The "Python" here is a shell script that hands over to the
// system's; PATH is emptied so the system's is not found first.
void TestPortablePython(const std::string& python) {
    TempDir temp("python");
    const fs::path stage = temp.folder / "stage" / "python" / "bin" / "python3";
    WriteFile(stage, "#!/bin/sh\necho portable >> \"" + PathToUtf8(temp.folder / "used.txt") +
                         "\"\nexec \"" + python + "\" \"$@\"\n");
    fs::permissions(stage, fs::perms::owner_all, fs::perm_options::add);
    const fs::path archive = temp.folder / "src" / "python-test.tar.gz";
    if (!MakeArchive(archive, {temp.folder / "stage" / "python"})) {
        std::cout << "SKIP portable Python: this build cannot write archives\n";
        return;
    }
    FakeRelease release(temp, "v9.9.9");
    const std::string base = "https://releases.test/colibri/releases";
    FakeFetch fetch;
    fetch.files["test://python.tar.gz"] = archive;
    fetch.files[base + "/latest/download/SHA256SUMS.txt"] = release.sums;
    fetch.files[base + "/download/v9.9.9/colibri-v9.9.9-test-x86_64.zip"] = release.archive;

    ColibriInstallPlatform platform = TestPlatform();
    platform.pythonUrl    = "test://python.tar.gz";
    platform.pythonAsset  = "python-test.tar.gz";
    platform.pythonSha256 = std::string(64, 'f');   // not this file: refused
    ColibriInstallOptions options;
    options.setupHome   = PathToUtf8(temp.folder / "home");
    options.platform    = platform;
    options.releasesUrl = base;
    options.fetch       = fetch.Make();

    const char* savedPath = std::getenv("PATH");
    const std::string pathBefore = savedPath ? savedPath : "";
    setenv("PATH", PathToUtf8(temp.folder / "empty").c_str(), 1);

    ColibriRuntime runtime = InstallColibriRuntime(options);
    EXPECT_TRUE(!runtime.ok);
    EXPECT_TRUE(Contains(runtime.error, "not the expected file"));
    EXPECT_TRUE(!fs::exists(temp.folder / "home" / "python"));

    platform.pythonSha256 = Sha256(archive);
    options.platform = platform;
    runtime = InstallColibriRuntime(options);
    setenv("PATH", pathBefore.c_str(), 1);
    if (!runtime.ok) std::cerr << runtime.error << "\n";
    EXPECT_TRUE(runtime.ok);
    EXPECT_TRUE(runtime.pythonDownloaded);
    EXPECT_TRUE(runtime.colibriDownloaded);
    EXPECT_EQ(runtime.python.front(), ColibriManagedPythonPath(options.setupHome));
    EXPECT_TRUE(fs::is_regular_file(PathFromUtf8(ColibriManagedPythonPath(options.setupHome))));
    EXPECT_TRUE(!fs::exists(temp.folder / "home" / "python.partial"));

    // The launcher runs with it from then on: a setup there, then Start.
    ColibriInstallOptions setupOptions;
    setupOptions.setupHome = options.setupHome;
    const ColibriSetupRun run = RunColibriSetup(runtime, "tiny-4b", setupOptions);
    EXPECT_TRUE(run.ok);
    fs::remove(temp.folder / "used.txt");
    const ColibriCommandResult start = StartColibriServer(run.setup);
    EXPECT_TRUE(start.ok);
    EXPECT_TRUE(Contains(ReadFile(temp.folder / "used.txt"), "portable"));
}
#endif

} // namespace

int main() {
    TestPlatforms();
    TestParseModelList();
    if (!ColibriCanInstall()) {
        std::cout << "SKIP install steps: this build cannot install colibri\n";
        std::cout << "test_colibri_install: all passed\n";
        return 0;
    }
    const std::string python = SystemPython();
    if (python.empty()) {
        std::cout << "SKIP install steps: no Python 3.10 or newer here\n";
        std::cout << "test_colibri_install: all passed\n";
        return 0;
    }
    TestRelease(python);
    TestExistingLauncher(python);
    TestListAndSetup(python);
#if !defined(_WIN32)
    TestPortablePython(python);
#endif
    std::cout << "test_colibri_install: all passed\n";
    return 0;
}

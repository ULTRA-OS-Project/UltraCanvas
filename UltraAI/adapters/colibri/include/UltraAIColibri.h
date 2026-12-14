// UltraAI/adapters/colibri/include/UltraAIColibri.h
// The `colibri` provider: chat on colibri (github.com/JustVugg/colibri), a
// pure-C engine that runs very large open mixture-of-experts models - GLM,
// Kimi, DeepSeek, Qwen, MiMo and others - on the machine the user already
// has, keeping the dense part of the model in RAM and reading the experts
// from the disk as the model asks for them. It is installed with its own
// one-step setup (`./start-here.sh`, `START-HERE.bat`, or `coli setup`), or
// by UltraAI on the user's request: a portable Python when none is there,
// colibri's prebuilt release and a model, through that same setup (see
// "installing colibri" below).
//
// colibri serves the OpenAI Chat Completions API (`coli serve`, `coli web`,
// `coli start`), so the wire protocol is the OpenAI adapter's. What lives
// here is what is colibri's own:
//
//   - finding the server: the address `coli setup` wrote into its
//     setup.json (ColibriSetupHome), else http://127.0.0.1:8000;
//   - knowing it is colibri: it answers with "Server: colibri ...", so
//     another server on the same port (vLLM's default is 8000 too) is
//     named, not talked to;
//   - the model: colibri serves one model and refuses a request that names
//     another, so a request without a model gets the one GET /v1/models
//     reports;
//   - its state: loading (the port is bound but nothing answers until the
//     model is read), restarting (503 while its engine starts again), ready;
//   - starting and stopping it through its own launcher (`coli start`,
//     `coli stop`), and starting it on the first request when asked to;
//   - installing it where it is not (InstallColibriRuntime,
//     ListColibriModels, RunColibriSetup).
//
// config fields used (CreateColibriTextLLM):
//   baseUrl       - the server root ("http://127.0.0.1:8000"; a trailing
//       "/v1" is taken off). Empty: the address in colibri's setup.json,
//       else http://127.0.0.1:8000. A configured address is used whatever
//       server answers there (a reverse proxy may drop the Server header);
//       a found one must be colibri.
//   defaultModel  - used when ChatRequest::model is empty. Empty: the model
//       the server serves. Leave it empty: colibri answers a model it does
//       not serve with 404, and the served one changes with `coli setup`.
//   apiKey / apiKeyVaultRef - optional; colibri runs keyless unless it was
//       started with COLI_API_KEY, which it then wants as a Bearer token.
//   timeoutMs     - the default 60 s is raised to 30 minutes: a model that
//       streams its experts from the disk can take minutes for an answer.
//   providerOptions["setup_home"] - string: the folder colibri's setup
//       keeps setup.json in, when it is not the one ColibriSetupHome()
//       names (colibri's COLI_SETUP_HOME).
//   providerOptions["autostart"]  - bool: when nothing answers and a
//       finished setup is there, start it (`coli start`) and wait for the
//       model to load before the request goes out. Off by default.
//   providerOptions["start_timeout_ms"] - int: how long that wait may be
//       (default 15 minutes: the largest models take minutes to load).
//   other providerOptions - passed through to the OpenAI delegate.
//
// Construction never performs I/O; the server is looked for on first use
// and again after a failure, so an adapter made before colibri was started
// works once it is. Calls fail with ErrorCode::NetworkError when nothing
// answers (the message says how to start it), ErrorCode::ProviderError
// with providerCode "not-colibri" when another server answers, and
// ErrorCode::Timeout with providerCode "loading" when colibri is still
// reading its model.
//
// Registered as provider id "colibri" with runsLocally = true, after
// "local" and "llama-cpp" in UltraAI's local-first routing for textllm
// and translator (UltraAIRouting.h). The default route (no provider named)
// takes it only where colibri is set up (ColibriTakesDefaultRoute), so
// on a computer without it the route goes on to "qwen" as before.
// Version: 0.2.0 - installing colibri: InstallColibriRuntime (a portable Python and
//                  colibri's release), ListColibriModels, RunColibriSetup;
//                  ColibriManagedPythonPath, which the launcher tries first
// Version: 0.1.2 - ColibriChatPageAnswers, ColibriChatPageCommand
// Version: 0.1.1 - ProbeColibriServerFor
// Version: 0.1.0
// Last Modified: 2026-12-14
// Author: UltraAI Module
#pragma once

#include "UltraAITextLLM.h"
#include "UltraAITransport.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace UltraAI {

// Where colibri's server listens when nothing says otherwise.
inline constexpr const char* kColibriDefaultBaseUrl = "http://127.0.0.1:8000";

// ===== colibri's setup =====

enum class ColibriHostPlatform { Windows, MacOS, Unix };

// The folder `coli setup` keeps setup.json in, by colibri's own rule:
// COLI_SETUP_HOME when set; %LOCALAPPDATA%\colibri on Windows (without it,
// <home>\AppData\Local\colibri); ~/Library/Application Support/colibri on
// macOS; $XDG_DATA_HOME/colibri, else ~/.local/share/colibri, elsewhere.
// Pure, so every platform's rule is testable anywhere; empty when nothing
// names a place. A leading "~" in COLI_SETUP_HOME is the home folder.
std::string ColibriSetupHomeFor(ColibriHostPlatform platform,
                                const std::string& coliSetupHome,
                                const std::string& xdgDataHome,
                                const std::string& localAppData,
                                const std::string& home);

// ColibriSetupHomeFor on this computer, from its environment (UTF-8).
std::string ColibriSetupHome();

// What `coli setup` wrote into setup.json: the model it installed, the
// engine build and where the server listens.
struct ColibriSetup {
    bool found = false;           // setup.json was there and readable
    bool ready = false;           // the setup finished: status "ready" and a launcher
    std::string setupHome;        // the folder it was read from
    std::string configPath;       // <setupHome>/setup.json
    std::string status;           // "ready", or the phase a setup stopped in
    std::string modelCatalogueId; // colibri's catalogue id ("qwen36-35b"); may be empty
    std::string modelName;        // "Qwen3.6 35B-A3B", or the family's name
    std::string modelDir;         // the model's folder
    std::string family;           // the engine family ("qwen36", "glm", "kimi", ...)
    std::string backend;          // "cpu", "vulkan", "cuda", "metal"
    std::string launcher;         // the `coli` script `coli start` runs
    std::string host;             // what the server binds ("127.0.0.1")
    int port = 0;
    std::string baseUrl;          // http://<host>:<port>, 0.0.0.0 shown as 127.0.0.1
    std::string browserUrl;       // colibri's own chat in a browser, when it has one
};

// Parse the text of a setup.json. False with a reason when it is not one
// (a missing or newer format version is refused, as colibri refuses it).
bool ParseColibriSetup(const std::string& jsonText, ColibriSetup& out,
                       std::string* outError = nullptr);

// Read <setupHome>/setup.json (setupHome empty: ColibriSetupHome()). False
// with a reason when there is none or it cannot be read; `out.setupHome`
// and `out.configPath` are filled either way.
bool ReadColibriSetup(ColibriSetup& out, std::string* outError = nullptr,
                      const std::string& setupHome = {});

// ===== the server =====

enum class ColibriServerState {
    NotRunning,   // nothing answers at the address
    Loading,      // the port answers nothing yet: the model is being read
    Restarting,   // 503: the engine stopped and is starting again
    Ready,        // /health is ok
    NotColibri,   // another server answers at the address
    Unreachable,  // something else went wrong (a TLS or HTTP error)
};

struct ColibriServerStatus {
    ColibriServerState state = ColibriServerState::NotRunning;
    std::string baseUrl;          // the address asked
    std::string modelId;          // the model it serves (GET /v1/models); the request's "model"
    std::string family;           // its engine family (/health "arch", when the key allows)
    int64_t contextTokens = 0;    // the context its engine holds; 0 unknown
    int64_t maxTokens = 0;        // its default answer ceiling; 0 unknown
    bool acceptsImages = false;   // a vision model with its tower loaded
    bool supportsTools = true;    // false for the families without tool calls (Inkling, OLMoE)
    bool needsKey = false;        // it was started with COLI_API_KEY and refused ours
    std::string message;          // what was seen, in a sentence
};

// Ask the server at `baseUrl` (its root, without "/v1") what it is doing:
// GET /health, then GET /v1/models when it is ready. `requireColibri`:
// a server that does not say "Server: colibri" is NotColibri. Blocks for
// up to about twice `timeoutMs`; for a worker thread. `transport` null =
// the production transport (none in a build without UltraNet: the status
// is Unreachable and says so).
ColibriServerStatus ProbeColibriServer(const std::string& baseUrl,
                                       const std::string& apiKey = {},
                                       std::shared_ptr<ITransport> transport = nullptr,
                                       int timeoutMs = 2000,
                                       bool requireColibri = true);

// "Ready", "Loading the model", ... - for a status line (English; an
// application translates its own).
const char* ColibriServerStateName(ColibriServerState state);

// Whether colibri's own chat page answers at `setup.browserUrl`: its root
// is asked, and colibri's page is HTTP 200 and HTML that names colibri.
// The page is a server of its own beside the API (ui/server.py, on the
// API's port + 790): `coli start` and `coli web` start it, `coli serve`
// does not, and `coli ui` adds it to a server that runs. False when the
// setup has no address for it. Blocks for up to `timeoutMs`; for a worker
// thread. `transport` null = the production transport.
bool ColibriChatPageAnswers(const ColibriSetup& setup,
                            std::shared_ptr<ITransport> transport = nullptr,
                            int timeoutMs = 1500);

// The command that starts colibri's chat page beside a server that runs
// without it: "coli ui" for the default port 8000, with --port and
// --backend for another ("coli ui --port 8913 --backend
// http://127.0.0.1:8123").
std::string ColibriChatPageCommand(const ColibriSetup& setup);

// ===== starting and stopping =====

struct ColibriLaunchOptions {
    // The Python 3 that runs colibri's launcher. Empty: the one UltraAI
    // installed (ColibriManagedPythonPath) when it is there, then the first
    // that starts of py -3 / python / python3 on Windows; Homebrew's, then
    // python3 on macOS (an application started from the Finder has no
    // shell PATH); python3, then python elsewhere.
    std::string python;
    // Open colibri's own chat in the browser once it is up (`coli start`
    // without --no-browser). Off: the application shows its own.
    bool openBrowser = false;
};

struct ColibriCommandResult {
    bool ok = false;
    int exitCode = -1;
    std::string output;           // what the launcher printed (its last lines)
    std::string error;            // why it failed, in a sentence
};

// `coli start --json` for the setup in `setup`: the configured model, in
// the background, its log in <setupHome>/logs/serve.log. Returns once the
// launcher has started the server (a few seconds) - the model may still be
// loading; ProbeColibriServer says when it is ready. A server already
// running is left as it is. Blocks; for a worker thread. Needs the
// UltraCanvas core in the build (it runs the launcher with
// RunProcessCaptured); without it, it fails and says so.
ColibriCommandResult StartColibriServer(const ColibriSetup& setup,
                                        const ColibriLaunchOptions& options = {});

// `coli stop --port <port>`: the server and its engine, drained first.
// Blocks up to two minutes; for a worker thread.
ColibriCommandResult StopColibriServer(const ColibriSetup& setup,
                                       const ColibriLaunchOptions& options = {});

// Whether this build can run colibri's launcher (Start / Stop above).
bool ColibriCanRunLauncher();

// ===== installing colibri =====
//
// Where colibri is not set up, UltraAI can install it on the user's
// request, in three steps. Each blocks (for a worker thread), reports its
// progress and stops soon after `cancel` is set:
//
//   1. InstallColibriRuntime - a Python 3.10 or newer and colibri's
//      launcher. The Python is the one an earlier install put in
//      <setupHome>/python, else the system's, else a portable CPython
//      downloaded now (python-build-standalone; its version and SHA-256
//      are built in) and unpacked there. The launcher is the one a setup
//      already names, else colibri's prebuilt release for this system (the
//      latest, from github.com/JustVugg/colibri/releases), checked against
//      the release's SHA256SUMS.txt and unpacked into
//      <setupHome>/runtime/colibri-<tag>, where colibri's own setup unpacks
//      one.
//   2. ListColibriModels - colibri's catalogue as it fits this computer
//      (`coli setup --list --json`; a few seconds, as it measures the
//      memory and the processor).
//   3. RunColibriSetup - colibri's own setup for one model (`coli setup
//      --json --no-start --model <id>`): it chooses the engine build,
//      downloads the model from Hugging Face and writes setup.json. A
//      download that is stopped goes on where it stopped the next time.
//
// StartColibriServer then starts it, with the same Python. Every step
// needs the UltraCanvas core, UltraNet, UltraCrypt and VirtualFS in the
// build (ColibriCanInstall); without them each fails and says so.

// What the installer fetches for one system.
struct ColibriInstallPlatform {
    bool supported = false;       // colibri publishes a prebuilt release for it
    std::string releaseSuffix;    // colibri's asset is colibri-<tag>-<suffix>
    std::string pythonUrl;        // the portable CPython for it
    std::string pythonAsset;      // that file's name
    std::string pythonSha256;     // its SHA-256, lowercase hex
};

// The release and the portable Python for `platform` on processor
// `machine` ("x86_64", "aarch64"; "amd64", "x64" and "arm64" are taken
// too). Unix is Linux here. Supported: Linux on x86-64 and ARM64, macOS
// on Apple silicon, Windows on x86-64 - where colibri publishes a prebuilt
// release. Elsewhere colibri is built from its source, as its README says.
ColibriInstallPlatform ColibriInstallPlatformFor(ColibriHostPlatform platform,
                                                 const std::string& machine);

// ColibriInstallPlatformFor this computer (unsupported on a Unix that is
// not Linux).
ColibriInstallPlatform ColibriInstallPlatformHere();

// The version of the portable Python the installer downloads ("3.13.18").
const char* ColibriPortablePythonVersion();

// Where the installer puts its Python in `setupHome` (empty:
// ColibriSetupHome()): <setupHome>/python/python.exe on Windows,
// <setupHome>/python/bin/python3 elsewhere - whether or not it is there.
std::string ColibriManagedPythonPath(const std::string& setupHome = {});

// Whether this build can install colibri (the steps above).
bool ColibriCanInstall();

enum class ColibriInstallStage {
    FindingPython,        // trying the Pythons that are there
    DownloadingPython,    // done / total in bytes
    UnpackingPython,
    FindingRelease,       // reading the release's SHA256SUMS.txt
    DownloadingColibri,   // done / total in bytes
    UnpackingColibri,
    ListingModels,        // colibri measures the computer
    Preparing,            // colibri's setup chooses the engine build
    DownloadingModel,     // done / total in bytes, speed and time left
    Finishing,            // the model is there; the setup writes setup.json
};

struct ColibriInstallProgress {
    ColibriInstallStage stage = ColibriInstallStage::FindingPython;
    uint64_t done = 0;            // bytes so far, in the download stages
    uint64_t total = 0;           // 0: not known
    double bytesPerSecond = 0;    // DownloadingModel: colibri's own measure; 0 unknown
    int64_t secondsLeft = -1;     // DownloadingModel: -1 unknown
    // What is being fetched: the Python version ("3.13.18"), the release
    // tag ("v2.4.0"), the model's id, or (DownloadingModel) the file.
    std::string item;
};

// Fetch `url` into the file `destPathUtf8` (created or replaced).
// `onProgress(done, total)` is called on the calling thread as bytes
// arrive (total 0 when not known); false from it stops the transfer. False
// with a reason when the file did not arrive whole.
using ColibriFetch = std::function<bool(
    const std::string& url, const std::string& destPathUtf8,
    const std::function<bool(uint64_t done, uint64_t total)>& onProgress,
    std::string& outError)>;

struct ColibriInstallOptions {
    std::string setupHome;        // empty: ColibriSetupHome()
    std::string releaseTag;       // a release to install ("v2.4.0"); empty: the latest,
                                  // or the launcher a setup already names
    std::string python;           // a Python 3.10+ to use: no lookup, no download
    std::string modelsFolder;     // where models go (coli setup --dir); empty: colibri's
                                  // own (~/colibri-models)
    // The release and Python to fetch; unset: ColibriInstallPlatformHere().
    std::optional<ColibriInstallPlatform> platform;
    std::string releasesUrl = "https://github.com/JustVugg/colibri/releases";
    ColibriFetch fetch;           // empty: UltraNet (https, redirects to https only)
    std::shared_ptr<std::atomic<bool>> cancel;   // set it to stop
    // Called on the thread that runs the step. Must not block.
    std::function<void(const ColibriInstallProgress&)> onProgress;
};

// What step 1 gives the other two.
struct ColibriRuntime {
    bool ok = false;
    bool cancelled = false;
    std::string error;            // why it failed, in a sentence (English)
    std::vector<std::string> python;   // the program (and its arguments) that runs Python
    std::string pythonVersion;    // "3.13.18"
    bool pythonDownloaded = false;     // the portable Python was installed now
    std::string launcher;         // colibri's `coli`
    std::string releaseTag;       // the release it came from ("v2.4.0"); empty: a setup's own
    bool colibriDownloaded = false;    // the release was unpacked now
};

// Step 1. Fetches nothing that is already there.
ColibriRuntime InstallColibriRuntime(const ColibriInstallOptions& options = {});

// One model of colibri's catalogue, as it fits this computer.
struct ColibriModelChoice {
    std::string id;               // "bonsai-4b": RunColibriSetup's modelId
    std::string name;             // "Ternary-Bonsai-2-4B Q2_0"
    std::string family;           // the engine family
    std::string kind;             // "text" or "image"
    double downloadGb = 0;        // the download, in GB (10^9 bytes)
    double ramMinGb = 0;          // the memory it needs ...
    double ramGoodGb = 0;         // ... and the memory it runs well with
    bool fits = false;            // this computer's memory and disk hold it
    bool recommended = false;     // colibri's pick for this computer
    std::string status;           // "good", "tight", "needs-ram", ...
    std::string reason;           // why, in colibri's words (English)
    std::string summary;          // what it is (English)
    std::string licenseNote;      // what its licence asks, when anything
    double tokensPerSecond = 0;   // colibri's estimate of its speed here; 0 unknown
};

struct ColibriModelList {
    bool ok = false;
    bool cancelled = false;
    std::string error;
    std::vector<ColibriModelChoice> models;   // in colibri's order: its pick first
};

// Parse `coli setup --list --json`. False with a reason when it is not a list.
bool ParseColibriModelList(const std::string& jsonText, std::vector<ColibriModelChoice>& out,
                           std::string* outError = nullptr);

// Step 2.
ColibriModelList ListColibriModels(const ColibriRuntime& runtime,
                                   const ColibriInstallOptions& options = {});

struct ColibriSetupRun {
    bool ok = false;
    bool cancelled = false;       // stopped; the same call goes on where it stopped
    std::string error;            // why it failed, in colibri's words when it said
    ColibriSetup setup;           // the setup it wrote, when ok
};

// Step 3, for the model `modelId` (ColibriModelChoice::id). Refuses to
// start while another setup in the same folder is running. A setup that
// is already complete for that model ends in a few seconds.
ColibriSetupRun RunColibriSetup(const ColibriRuntime& runtime, const std::string& modelId,
                                const ColibriInstallOptions& options = {});

// ===== the provider =====

// Create a colibri ITextLLM (see the head of this file). `transport`
// null = the production transport (a test injects one).
std::unique_ptr<ITextLLM> CreateColibriTextLLM(
    const TextLLMConfig& config,
    Error* outError = nullptr,
    std::shared_ptr<ITransport> transport = nullptr);

// What answers where a colibri provider made from `config` looks: the
// address found as the provider finds it (baseUrl, else colibri's setup,
// else the default), its key when one is configured, colibri required
// unless the address was given. For an application that says what a
// request is waiting for - colibri starting, loading its model - while it
// waits. Blocks up to `timeoutMs`; for a worker thread.
ColibriServerStatus ProbeColibriServerFor(const TextLLMConfig& config,
                                          std::shared_ptr<ITransport> transport = nullptr,
                                          int timeoutMs = 2000);

// Whether the default route may take colibri for `config`: its setup is
// there and finished (setup.json, in providerOptions["setup_home"] or
// ColibriSetupHome()). Reads one small file, asks no server. When false,
// `outError` says why; a provider named "colibri" is always created.
bool ColibriTakesDefaultRoute(const TextLLMConfig& config, Error* outError = nullptr);

} // namespace UltraAI

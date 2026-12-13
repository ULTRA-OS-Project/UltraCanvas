// UltraAI/adapters/colibri/include/UltraAIColibri.h
// The `colibri` provider: chat on colibri (github.com/JustVugg/colibri), a
// pure-C engine that runs very large open mixture-of-experts models - GLM,
// Kimi, DeepSeek, Qwen, MiMo and others - on the machine the user already
// has, keeping the dense part of the model in RAM and reading the experts
// from the disk as the model asks for them. The user installs it with its
// own one-step setup (`./start-here.sh`, `START-HERE.bat`, or `coli setup`);
// UltraAI downloads none of it.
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
//     `coli stop`), and starting it on the first request when asked to.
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
// Version: 0.1.2 - ColibriChatPageAnswers, ColibriChatPageCommand
// Version: 0.1.1 - ProbeColibriServerFor
// Version: 0.1.0
// Last Modified: 2026-12-13
// Author: UltraAI Module
#pragma once

#include "UltraAITextLLM.h"
#include "UltraAITransport.h"

#include <cstdint>
#include <memory>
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
    // The Python 3 that runs colibri's launcher. Empty: the first that
    // starts of py -3 / python / python3 on Windows; Homebrew's, then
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

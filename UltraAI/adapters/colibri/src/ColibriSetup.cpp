// UltraAI/adapters/colibri/src/ColibriSetup.cpp
// What the colibri provider knows about colibri itself: where its setup
// keeps setup.json and what is in it, what its server is doing (probed over
// HTTP), and running its launcher to start and stop it. The chat itself is
// ColibriTextLLM.cpp.
// Version: 0.2.0 - the Python the installer put in the setup folder is tried first;
//                  CleanTail, PythonCandidates and LauncherEnvironment shared
//                  with the installer (ColibriInstall.cpp)
// Version: 0.1.1 - ColibriChatPageAnswers, ColibriChatPageCommand
// Version: 0.1.0
// Last Modified: 2026-12-14
// Author: UltraAI Module

#include "UltraAIColibri.h"
#include "ColibriInternal.h"

#ifdef ULTRAAI_HAS_ULTRANET
#include "UltraAIUltraNetTransport.h"
#endif
#ifdef ULTRAAI_COLIBRI_HAS_PROCESS
#include "UltraCanvasUtils.h"   // RunProcessCaptured
#endif
#include "UltraCanvasPathUtf8.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>
#include <utility>

namespace UltraAI {

namespace {

using nlohmann::json;

// colibri refuses a setup.json of another format version (setup_flow.py's
// CONFIG_VERSION); so does this.
constexpr int kSetupFormatVersion = 1;

std::string Lowered(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

std::string StringField(const json& object, const char* key) {
    if (!object.is_object()) return {};
    auto it = object.find(key);
    return it != object.end() && it->is_string() ? it->get<std::string>() : std::string();
}

int64_t IntField(const json& object, const char* key) {
    if (!object.is_object()) return 0;
    auto it = object.find(key);
    if (it == object.end()) return 0;
    if (it->is_number_integer()) return it->get<int64_t>();
    if (it->is_number_unsigned()) return static_cast<int64_t>(it->get<uint64_t>());
    return 0;
}

// The host as an address: what colibri shows for a server bound to every
// interface, and brackets around an IPv6 literal.
std::string ShownHost(const std::string& host) {
    if (host.empty() || host == "0.0.0.0" || host == "::") return "127.0.0.1";
    if (host.find(':') != std::string::npos && host.front() != '[') return "[" + host + "]";
    return host;
}

// colibri's `coli web` puts its chat 790 ports above the API's
// (setup_flow.py's ui_port_for), or below it where that would pass 65535.
int ChatPortFor(int apiPort) {
    return apiPort + 790 <= 65535 ? apiPort + 790 : apiPort - 790;
}

std::string JoinPath(const std::string& folder, const char* leaf) {
    return UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(folder) / leaf);
}

std::shared_ptr<ITransport> ProductionTransport() {
#ifdef ULTRAAI_HAS_ULTRANET
    return std::make_shared<UltraNetTransport>(false);     // asks whether the server is there
#else
    return nullptr;
#endif
}

} // namespace

// ===== colibri's setup =====

std::string ColibriSetupHomeFor(ColibriHostPlatform platform,
                                const std::string& coliSetupHome,
                                const std::string& xdgDataHome,
                                const std::string& localAppData,
                                const std::string& home) {
    namespace fs = std::filesystem;
    if (!coliSetupHome.empty()) {
        // As colibri reads it: "~" is the home, a relative path is taken
        // from the current folder.
        std::string expanded = coliSetupHome;
        if (!home.empty() && (expanded == "~" || expanded.rfind("~/", 0) == 0 ||
                              expanded.rfind("~\\", 0) == 0)) {
            expanded = home + expanded.substr(1);
        }
        std::error_code ec;
        const fs::path absolute = fs::absolute(UltraCanvas::PathFromUtf8(expanded), ec);
        return UltraCanvas::PathToUtf8(ec ? UltraCanvas::PathFromUtf8(expanded)
                                          : absolute.lexically_normal());
    }
    switch (platform) {
        case ColibriHostPlatform::Windows: {
            fs::path base;
            if (!localAppData.empty()) {
                base = UltraCanvas::PathFromUtf8(localAppData);
            } else if (!home.empty()) {
                base = UltraCanvas::PathFromUtf8(home) / "AppData" / "Local";
            } else {
                return {};
            }
            return UltraCanvas::PathToUtf8(base / "colibri");
        }
        case ColibriHostPlatform::MacOS:
            // colibri ignores XDG_DATA_HOME on macOS.
            if (home.empty()) return {};
            return UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(home) / "Library" /
                                           "Application Support" / "colibri");
        case ColibriHostPlatform::Unix:
            break;
    }
    if (!xdgDataHome.empty()) {
        return UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(xdgDataHome) / "colibri");
    }
    if (home.empty()) return {};
    return UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(home) / ".local" / "share" /
                                   "colibri");
}

std::string ColibriSetupHome() {
#if defined(_WIN32)
    const ColibriHostPlatform platform = ColibriHostPlatform::Windows;
    std::string home = UltraCanvas::GetEnvUtf8("USERPROFILE");
    if (home.empty()) home = UltraCanvas::GetEnvUtf8("HOME");
#elif defined(__APPLE__)
    const ColibriHostPlatform platform = ColibriHostPlatform::MacOS;
    const std::string home = UltraCanvas::GetEnvUtf8("HOME");
#else
    const ColibriHostPlatform platform = ColibriHostPlatform::Unix;
    const std::string home = UltraCanvas::GetEnvUtf8("HOME");
#endif
    return ColibriSetupHomeFor(platform, UltraCanvas::GetEnvUtf8("COLI_SETUP_HOME"),
                               UltraCanvas::GetEnvUtf8("XDG_DATA_HOME"),
                               UltraCanvas::GetEnvUtf8("LOCALAPPDATA"), home);
}

bool ParseColibriSetup(const std::string& jsonText, ColibriSetup& out, std::string* outError) {
    const json doc = json::parse(jsonText, nullptr, /*allow_exceptions=*/false);
    if (doc.is_discarded() || !doc.is_object()) {
        if (outError) *outError = "colibri's setup.json is not a JSON object";
        return false;
    }
    const int64_t version = IntField(doc, "version");
    if (version != kSetupFormatVersion) {
        if (outError) {
            *outError = "colibri's setup.json has format version " + std::to_string(version) +
                        ", not " + std::to_string(kSetupFormatVersion) +
                        ": run colibri's setup again, or update UltraAI";
        }
        return false;
    }

    out.found    = true;
    out.status   = StringField(doc, "status");
    out.modelDir = StringField(doc, "model_dir");
    out.family   = StringField(doc, "family");
    out.backend  = StringField(doc, "backend");
    out.launcher = StringField(doc, "launcher");
    if (auto model = doc.find("model"); model != doc.end() && model->is_object()) {
        out.modelCatalogueId = StringField(*model, "id");
        out.modelName        = StringField(*model, "name");
    }
    if (out.modelName.empty()) out.modelName = out.family;

    out.host = StringField(doc, "host");
    if (out.host.empty()) out.host = "127.0.0.1";
    const int64_t port = IntField(doc, "port");
    out.port = port > 0 && port <= 65535 ? static_cast<int>(port) : 0;
    if (out.port) {
        const std::string shown = ShownHost(out.host);
        out.baseUrl    = "http://" + shown + ":" + std::to_string(out.port);
        out.browserUrl = "http://" + shown + ":" + std::to_string(ChatPortFor(out.port)) + "/";
    } else {
        out.baseUrl = kColibriDefaultBaseUrl;
    }
    out.ready = out.status == "ready" && !out.launcher.empty();
    return true;
}

bool ReadColibriSetup(ColibriSetup& out, std::string* outError, const std::string& setupHome) {
    out = ColibriSetup{};
    out.setupHome = setupHome.empty() ? ColibriSetupHome() : setupHome;
    if (out.setupHome.empty()) {
        if (outError) *outError = "no home folder: cannot tell where colibri's setup is";
        return false;
    }
    out.configPath = JoinPath(out.setupHome, "setup.json");

    std::ifstream file(UltraCanvas::PathFromUtf8(out.configPath), std::ios::binary);
    if (!file.is_open()) {
        if (outError) *outError = "colibri is not set up here: there is no " + out.configPath;
        return false;
    }
    std::ostringstream text;
    text << file.rdbuf();

    const std::string home = out.setupHome;
    const std::string path = out.configPath;
    if (!ParseColibriSetup(text.str(), out, outError)) {
        out.setupHome  = home;
        out.configPath = path;
        return false;
    }
    out.setupHome  = home;
    out.configPath = path;
    // A setup whose launcher has gone (the checkout moved or was deleted)
    // cannot be started; colibri says the same (config_ready).
    std::error_code ec;
    if (out.ready && !std::filesystem::is_regular_file(UltraCanvas::PathFromUtf8(out.launcher), ec)) {
        out.ready = false;
    }
    return true;
}

// ===== the server =====

namespace colibri_detail {

std::string NormalizeBaseUrl(std::string url) {
    while (!url.empty() && url.back() == '/') url.pop_back();
    if (url.size() >= 3 && Lowered(url.substr(url.size() - 3)) == "/v1") {
        url.resize(url.size() - 3);
        while (!url.empty() && url.back() == '/') url.pop_back();
    }
    return url;
}

bool IsColibriServerHeader(const std::string& serverHeader) {
    // "colibri Python/3.12.3" - BaseHTTPRequestHandler's server_version and
    // sys_version; colibri's own setup checks the first word the same way.
    const std::string lowered = Lowered(serverHeader);
    const size_t end = lowered.find_first_of(" \t/");
    return lowered.substr(0, end) == "colibri";
}

bool FamilyHasTools(const std::string& family) {
    // docs/api.md's tool-calling table: Inkling and OLMoE answer a request
    // with tools with HTTP 400.
    return family != "inkling" && family != "olmoe";
}

} // namespace colibri_detail

const char* ColibriServerStateName(ColibriServerState state) {
    switch (state) {
        case ColibriServerState::NotRunning:  return "Not running";
        case ColibriServerState::Loading:     return "Loading the model";
        case ColibriServerState::Restarting:  return "Restarting its engine";
        case ColibriServerState::Ready:       return "Ready";
        case ColibriServerState::NotColibri:  return "Another server";
        case ColibriServerState::Unreachable: return "Unreachable";
    }
    return "";
}

bool ColibriChatPageAnswers(const ColibriSetup& setup, std::shared_ptr<ITransport> transport,
                            int timeoutMs) {
    if (setup.browserUrl.empty()) return false;
    if (!transport) transport = ProductionTransport();
    if (!transport) return false;
    TransportRequest request;
    request.method    = "GET";
    request.url       = setup.browserUrl;
    request.timeoutMs = timeoutMs;
    Error error;
    const TransportResponse page = transport->Request(request, &error);
    if (!error.IsOk() || page.statusCode != 200) return false;
    // "<title>Colibrì</title>": another program on that port serves
    // something else.
    return Lowered(page.GetHeader("content-type")).rfind("text/html", 0) == 0 &&
           Lowered(page.body).find("colibr") != std::string::npos;
}

std::string ColibriChatPageCommand(const ColibriSetup& setup) {
    // `coli ui` defaults: the page on 8790, the server at 127.0.0.1:8000.
    const int apiPort = setup.port > 0 ? setup.port : 8000;
    std::string command = "coli ui";
    if (const int chatPort = ChatPortFor(apiPort); chatPort != 8790) {
        command += " --port " + std::to_string(chatPort);
    }
    const std::string baseUrl = setup.baseUrl.empty() ? std::string(kColibriDefaultBaseUrl)
                                                      : setup.baseUrl;
    if (baseUrl != kColibriDefaultBaseUrl) command += " --backend " + baseUrl;
    return command;
}

ColibriServerStatus ProbeColibriServer(const std::string& baseUrl, const std::string& apiKey,
                                       std::shared_ptr<ITransport> transport, int timeoutMs,
                                       bool requireColibri) {
    using colibri_detail::IsColibriServerHeader;

    ColibriServerStatus status;
    status.baseUrl = colibri_detail::NormalizeBaseUrl(baseUrl.empty() ? kColibriDefaultBaseUrl
                                                                      : baseUrl);
    if (!transport) transport = ProductionTransport();
    if (!transport) {
        status.state   = ColibriServerState::Unreachable;
        status.message = "this build of UltraAI has no network transport (UltraNet)";
        return status;
    }

    auto get = [&](const std::string& path, Error& error) {
        TransportRequest request;
        request.method    = "GET";
        request.url       = status.baseUrl + path;
        request.timeoutMs = timeoutMs;
        if (!apiKey.empty()) request.headers.push_back({"authorization", "Bearer " + apiKey});
        error = {};
        return transport->Request(request, &error);
    };

    Error error;
    const TransportResponse health = get("/health", error);
    if (!error.IsOk()) {
        if (error.code == ErrorCode::Timeout) {
            // colibri binds its port before it reads the model and answers
            // nothing until the model is in: a connection that is accepted
            // and never answered is a model loading.
            status.state   = ColibriServerState::Loading;
            status.message = "colibri at " + status.baseUrl +
                             " accepts connections but answers nothing yet: it is loading its model";
        } else {
            status.state   = ColibriServerState::NotRunning;
            status.message = "nothing answers at " + status.baseUrl +
                             (error.message.empty() ? std::string() : " (" + error.message + ")");
        }
        return status;
    }

    const std::string server = health.GetHeader("server");
    if (requireColibri && !IsColibriServerHeader(server)) {
        status.state   = ColibriServerState::NotColibri;
        status.message = "the server at " + status.baseUrl + " is not colibri" +
                         (server.empty() ? std::string() : " (it says \"" + server + "\")");
        return status;
    }

    const json body = json::parse(health.body, nullptr, /*allow_exceptions=*/false);
    if (health.statusCode == 503) {
        status.state   = ColibriServerState::Restarting;
        status.message = "colibri at " + status.baseUrl + " is starting its engine again" +
                         (body.is_object() && !StringField(body, "status").empty()
                              ? " (" + StringField(body, "status") + ")" : std::string());
        return status;
    }
    if (health.statusCode != 200 || !body.is_object() || StringField(body, "status") != "ok") {
        status.state   = ColibriServerState::Unreachable;
        status.message = "colibri at " + status.baseUrl + " answered /health with HTTP " +
                         std::to_string(health.statusCode);
        return status;
    }

    status.state         = ColibriServerState::Ready;
    status.family        = StringField(body, "arch");   // only when the key allows
    status.contextTokens = IntField(body, "context_tokens");
    status.maxTokens     = IntField(body, "max_tokens");
    status.supportsTools = colibri_detail::FamilyHasTools(status.family);

    const TransportResponse models = get("/v1/models", error);
    if (!error.IsOk()) {
        status.message = "colibri at " + status.baseUrl + " is up, but listing its model failed (" +
                         error.message + ")";
        return status;
    }
    if (models.statusCode == 401 || models.statusCode == 403) {
        status.needsKey = true;
        status.message  = "colibri at " + status.baseUrl +
                          " was started with an API key (COLI_API_KEY) and " +
                          (apiKey.empty() ? "none was given" : "refused the one given");
        return status;
    }
    const json list = json::parse(models.body, nullptr, /*allow_exceptions=*/false);
    if (models.statusCode == 200 && list.is_object()) {
        auto data = list.find("data");
        if (data != list.end() && data->is_array() && !data->empty() && data->front().is_object()) {
            const json& entry = data->front();
            status.modelId = StringField(entry, "id");
            if (const int64_t context = IntField(entry, "context_length"); context > 0) {
                status.contextTokens = context;
            }
            if (auto modalities = entry.find("input_modalities");
                modalities != entry.end() && modalities->is_array()) {
                for (const json& m : *modalities) {
                    if (m.is_string() && m.get<std::string>() == "image") status.acceptsImages = true;
                }
            }
        }
    }
    status.message = status.modelId.empty()
        ? "colibri at " + status.baseUrl + " is ready, but reported no model"
        : "colibri at " + status.baseUrl + " serves " + status.modelId;
    return status;
}

// ===== starting and stopping =====

namespace colibri_detail {

std::string CleanTail(const std::string& text, size_t maxLines) {
    std::string plain;
    plain.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\x1b' && i + 1 < text.size() && text[i + 1] == '[') {
            size_t j = i + 2;
            while (j < text.size() && (std::isdigit(static_cast<unsigned char>(text[j])) ||
                                       text[j] == ';')) {
                ++j;
            }
            if (j < text.size()) {
                i = j;   // the final letter of the sequence
                continue;
            }
        }
        if (text[i] != '\r') plain += text[i];
    }
    std::vector<std::string> lines;
    std::istringstream stream(plain);
    for (std::string line; std::getline(stream, line);) {
        const size_t first = line.find_first_not_of(" \t");
        if (first == std::string::npos) continue;
        lines.push_back(line.substr(first));
    }
    const size_t from = lines.size() > maxLines ? lines.size() - maxLines : 0;
    std::string out;
    for (size_t i = from; i < lines.size(); ++i) {
        if (!out.empty()) out += '\n';
        out += lines[i];
    }
    return out;
}

std::vector<std::vector<std::string>> PythonCandidates(const std::string& setupHome,
                                                        const std::string& configured) {
    if (!configured.empty()) return {{configured}};
    std::vector<std::vector<std::string>> candidates;
    std::error_code ec;
    const std::string managed = ColibriManagedPythonPath(setupHome);
    if (!managed.empty() &&
        std::filesystem::is_regular_file(UltraCanvas::PathFromUtf8(managed), ec)) {
        candidates.push_back({managed});
    }
#if defined(_WIN32)
    // As colibri's own coli.cmd looks for one.
    candidates.push_back({"py", "-3"});
    candidates.push_back({"python"});
    candidates.push_back({"python3"});
#elif defined(__APPLE__)
    candidates.push_back({"/opt/homebrew/bin/python3"});
    candidates.push_back({"/usr/local/bin/python3"});
    candidates.push_back({"python3"});
#else
    candidates.push_back({"python3"});
    candidates.push_back({"python"});
#endif
    return candidates;
}

std::vector<std::pair<std::string, std::string>> LauncherEnvironment(const std::string& setupHome) {
    return {
        {"COLI_SETUP_HOME", setupHome},
        {"COLI_COLOR", "0"},
        {"PYTHONIOENCODING", "utf-8"},
    };
}

} // namespace colibri_detail

std::string ColibriManagedPythonPath(const std::string& setupHome) {
    const std::string home = setupHome.empty() ? ColibriSetupHome() : setupHome;
    if (home.empty()) return {};
#if defined(_WIN32)
    return UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(home) / "python" / "python.exe");
#else
    return UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(home) / "python" / "bin" / "python3");
#endif
}

namespace {

ColibriCommandResult RunLauncher(const ColibriSetup& setup, const ColibriLaunchOptions& options,
                                 const std::vector<std::string>& arguments) {
    ColibriCommandResult result;
    if (!setup.found) {
        result.error = "colibri is not set up here: run its setup first "
                       "(github.com/JustVugg/colibri: start-here.sh or START-HERE.bat)";
        return result;
    }
    std::error_code ec;
    if (setup.launcher.empty() ||
        !std::filesystem::is_regular_file(UltraCanvas::PathFromUtf8(setup.launcher), ec)) {
        result.error = "colibri's launcher " + (setup.launcher.empty() ? std::string("(none)")
                                                                       : setup.launcher) +
                       " is not there: run colibri's setup again";
        return result;
    }
#ifdef ULTRAAI_COLIBRI_HAS_PROCESS
    const std::vector<std::pair<std::string, std::string>> environment =
        colibri_detail::LauncherEnvironment(setup.setupHome);
    std::string notFound;
    for (const std::vector<std::string>& python :
         colibri_detail::PythonCandidates(setup.setupHome, options.python)) {
        std::vector<std::string> argv = python;
        argv.push_back(setup.launcher);
        argv.insert(argv.end(), arguments.begin(), arguments.end());
        const UltraCanvas::ProcessOutput run = UltraCanvas::RunProcessCaptured(argv, {}, environment);
        if (!run.started) {
            if (!notFound.empty()) notFound += ", ";
            notFound += python.front();
            continue;
        }
        result.exitCode = run.exitCode;
        result.output = colibri_detail::CleanTail(std::string(run.standardOutput.begin(), run.standardOutput.end()) +
                                  "\n" + run.standardError);
        result.ok = run.Succeeded();
        if (!result.ok) {
            result.error = "colibri's launcher stopped with code " + std::to_string(run.exitCode) +
                           (result.output.empty() ? std::string() : ":\n" + result.output);
        }
        return result;
    }
    result.error = "Python 3 was not found (tried " + notFound +
                   "): colibri's launcher needs it - install it from python.org or the "
                   "system's packages";
    return result;
#else
    (void)options;
    (void)arguments;
    result.error = "this build of UltraAI cannot run colibri's launcher (no UltraCanvas core): "
                   "start it with `coli start`";
    return result;
#endif
}

} // namespace

bool ColibriCanRunLauncher() {
#ifdef ULTRAAI_COLIBRI_HAS_PROCESS
    return true;
#else
    return false;
#endif
}

ColibriCommandResult StartColibriServer(const ColibriSetup& setup,
                                        const ColibriLaunchOptions& options) {
    if (setup.found && !setup.ready) {
        ColibriCommandResult result;
        result.error = "colibri's setup has not finished (" +
                       (setup.status.empty() ? std::string("no status") : setup.status) +
                       "): run its setup again";
        return result;
    }
    // --json: a background start that prints its status and returns.
    std::vector<std::string> arguments = {"start", "--json"};
    if (!options.openBrowser) arguments.push_back("--no-browser");
    return RunLauncher(setup, options, arguments);
}

ColibriCommandResult StopColibriServer(const ColibriSetup& setup,
                                       const ColibriLaunchOptions& options) {
    std::vector<std::string> arguments = {"stop"};
    if (setup.port > 0) {
        arguments.push_back("--port");
        arguments.push_back(std::to_string(setup.port));
    }
    return RunLauncher(setup, options, arguments);
}

} // namespace UltraAI

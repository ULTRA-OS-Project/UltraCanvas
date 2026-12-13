// UltraAI/tests/test_colibri_adapter.cpp
// Exercises the colibri provider offline through ScriptedTransport: where
// colibri's setup lives on each platform, reading setup.json, the server
// probe (not running, loading, restarting, ready, another server, a key
// wanted), the chat with the served model filled in, waiting while the
// model loads, looking for the server again after a failed call, streaming,
// an explicit base URL, capabilities, factory registration, when the
// default route may take colibri, probing the server a config names, and
// whether colibri's own chat page answers.
// Where the build can run colibri's launcher and a Python 3 is there, a
// fake launcher is started and stopped, and started on a first request
// (autostart).
//
// Plain asserts, as the other adapter tests; nlohmann/json inspects the
// recorded request bodies.

#include "UltraAIColibri.h"
#include "UltraAI.h"

#include "UltraCanvasPathUtf8.h"

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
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

Error TransportError(ErrorCode code, const std::string& message) {
    Error error;
    error.code    = code;
    error.message = message;
    return error;
}

TransportResponse JsonResponse(int status, const json& body,
                               const std::string& server = "colibri Python/3.12.3") {
    TransportResponse r;
    r.statusCode = status;
    r.headers    = {{"Content-Type", "application/json"}};
    if (!server.empty()) r.headers.push_back({"Server", server});
    r.body = body.dump();
    return r;
}

TransportResponse HealthOk(const std::string& arch = "qwen36") {
    return JsonResponse(200, json{{"status", "ok"}, {"arch", arch}, {"context_tokens", 32768},
                                  {"max_tokens", 4096}});
}

TransportResponse ModelsOf(const std::string& id, bool images = false) {
    json modalities = json::array({"text"});
    if (images) modalities.push_back("image");
    return JsonResponse(200, json{{"object", "list"},
                                  {"data", json::array({json{{"id", id},
                                                             {"object", "model"},
                                                             {"owned_by", "colibri"},
                                                             {"input_modalities", modalities},
                                                             {"capabilities", {"chat", "systemone"}},
                                                             {"context_length", 65536}}})}});
}

TransportResponse ChatCompletion(const std::string& model, const std::string& text) {
    return JsonResponse(200, json{{"id", "chatcmpl-1"},
                                  {"object", "chat.completion"},
                                  {"model", model},
                                  {"choices", json::array({json{
                                      {"index", 0},
                                      {"message", {{"role", "assistant"}, {"content", text}}},
                                      {"finish_reason", "stop"}}})},
                                  {"usage", {{"prompt_tokens", 5}, {"completion_tokens", 2}}}});
}

ChatRequest Hello() {
    ChatRequest req;
    Message message;
    message.role = Role::User;
    message.text = "ciao!";
    req.messages.push_back(message);
    return req;
}

// A setup folder of its own for each test, with a setup.json in it.
struct TempSetup {
    fs::path folder;
    explicit TempSetup(const std::string& name) {
        folder = fs::temp_directory_path() /
                 ("ultraai-colibri-" + name + "-" +
                  std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(folder);
    }
    ~TempSetup() {
        std::error_code ec;
        fs::remove_all(folder, ec);
    }
    std::string Path() const { return PathToUtf8(folder); }
    void Write(const std::string& name, const std::string& text) const {
        std::ofstream out(folder / PathFromUtf8(name), std::ios::binary);
        out << text;
    }
};

json SetupJson(int port, const std::string& launcher, const std::string& status = "ready") {
    return json{{"version", 1},
                {"status", status},
                {"model", {{"id", "qwen36-35b"}, {"name", "Qwen3.6 35B-A3B"},
                           {"repo", "JustVugg/qwen36-colibri"}, {"revision", nullptr}}},
                {"model_dir", "/home/u/colibri-models/qwen36-35b"},
                {"family", "qwen36"},
                {"launcher", launcher},
                {"engine", "/home/u/colibri/c/qwen36"},
                {"backend", "vulkan"},
                {"env", {{"COLI_VULKAN", "1"}}},
                {"args", {"web", "--model", "/home/u/colibri-models/qwen36-35b", "--host",
                          "127.0.0.1", "--port", std::to_string(port)}},
                {"ctx", 0},
                {"host", "0.0.0.0"},
                {"port", port},
                {"urls", {{"browser", "http://127.0.0.1:8790/"},
                          {"openai_base_url", "http://127.0.0.1:8000/v1"},
                          {"anthropic_base_url", "http://127.0.0.1:8000"}}}};
}

TextLLMConfig ConfigFor(const TempSetup& setup) {
    TextLLMConfig cfg;
    cfg.providerId = "colibri";
    cfg.providerOptions["setup_home"] = setup.Path();
    return cfg;
}

// ===== colibri's setup =====

void TestSetupHome() {
    EXPECT_EQ(ColibriSetupHomeFor(ColibriHostPlatform::Unix, "", "", "", "/home/erika"),
              PathToUtf8(PathFromUtf8("/home/erika") / ".local" / "share" / "colibri"));
    EXPECT_EQ(ColibriSetupHomeFor(ColibriHostPlatform::Unix, "", "/data", "", "/home/erika"),
              PathToUtf8(PathFromUtf8("/data") / "colibri"));
    // macOS: Application Support, whatever XDG_DATA_HOME says (colibri's rule).
    EXPECT_EQ(ColibriSetupHomeFor(ColibriHostPlatform::MacOS, "", "/data", "", "/Users/erika"),
              PathToUtf8(PathFromUtf8("/Users/erika") / "Library" /
                                      "Application Support" / "colibri"));
    EXPECT_EQ(ColibriSetupHomeFor(ColibriHostPlatform::Windows, "", "", "C:/Users/e/AppData/Local",
                                  "C:/Users/e"),
              PathToUtf8(PathFromUtf8("C:/Users/e/AppData/Local") / "colibri"));
    EXPECT_EQ(ColibriSetupHomeFor(ColibriHostPlatform::Windows, "", "", "", "C:/Users/e"),
              PathToUtf8(PathFromUtf8("C:/Users/e") / "AppData" / "Local" / "colibri"));
    EXPECT_EQ(ColibriSetupHomeFor(ColibriHostPlatform::Unix, "", "", "", ""), std::string());
    // COLI_SETUP_HOME wins everywhere; "~" is the home.
    const std::string own =
        ColibriSetupHomeFor(ColibriHostPlatform::Unix, "~/colibri-setup", "/data", "", "/home/erika");
    EXPECT_EQ(own, PathToUtf8(PathFromUtf8("/home/erika/colibri-setup").lexically_normal()));
}

void TestParseSetup() {
    ColibriSetup setup;
    std::string error;
    EXPECT_TRUE(ParseColibriSetup(SetupJson(8000, "/home/u/colibri/c/coli").dump(), setup, &error));
    EXPECT_TRUE(setup.found);
    EXPECT_TRUE(setup.ready);
    EXPECT_EQ(setup.modelCatalogueId, std::string("qwen36-35b"));
    EXPECT_EQ(setup.modelName, std::string("Qwen3.6 35B-A3B"));
    EXPECT_EQ(setup.family, std::string("qwen36"));
    EXPECT_EQ(setup.backend, std::string("vulkan"));
    EXPECT_EQ(setup.port, 8000);
    // A server bound to every interface is reached on loopback.
    EXPECT_EQ(setup.baseUrl, std::string("http://127.0.0.1:8000"));
    // colibri's chat sits 790 ports above the API.
    EXPECT_EQ(setup.browserUrl, std::string("http://127.0.0.1:8790/"));

    // A setup stopped half way is found, not ready.
    EXPECT_TRUE(ParseColibriSetup(SetupJson(8001, "/x/coli", "pending").dump(), setup, &error));
    EXPECT_TRUE(setup.found);
    EXPECT_TRUE(!setup.ready);

    // A format colibri itself would refuse is refused.
    json newer = SetupJson(8000, "/x/coli");
    newer["version"] = 2;
    EXPECT_TRUE(!ParseColibriSetup(newer.dump(), setup, &error));
    EXPECT_TRUE(error.find("version") != std::string::npos);
    EXPECT_TRUE(!ParseColibriSetup("not json", setup, &error));

    // No port: colibri's default address.
    json noPort = SetupJson(8000, "/x/coli");
    noPort.erase("port");
    EXPECT_TRUE(ParseColibriSetup(noPort.dump(), setup, &error));
    EXPECT_EQ(setup.baseUrl, std::string(kColibriDefaultBaseUrl));
}

void TestReadSetup() {
    TempSetup temp("read");
    ColibriSetup setup;
    std::string error;
    // Nothing there yet.
    EXPECT_TRUE(!ReadColibriSetup(setup, &error, temp.Path()));
    EXPECT_TRUE(error.find("setup.json") != std::string::npos);
    EXPECT_EQ(setup.setupHome, temp.Path());

    // A launcher that is there: ready. One that is gone: not.
    temp.Write("coli", "#!/usr/bin/env python3\n");
    temp.Write("setup.json", SetupJson(8123, PathToUtf8(temp.folder / "coli")).dump());
    EXPECT_TRUE(ReadColibriSetup(setup, &error, temp.Path()));
    EXPECT_TRUE(setup.ready);
    EXPECT_EQ(setup.baseUrl, std::string("http://127.0.0.1:8123"));
    EXPECT_EQ(setup.configPath, PathToUtf8(temp.folder / "setup.json"));

    temp.Write("setup.json", SetupJson(8123, PathToUtf8(temp.folder / "gone")).dump());
    EXPECT_TRUE(ReadColibriSetup(setup, &error, temp.Path()));
    EXPECT_TRUE(setup.found);
    EXPECT_TRUE(!setup.ready);
}

// ===== the server =====

void TestProbe() {
    {   // Nothing listens.
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptError(TransportError(ErrorCode::NetworkError, "connection refused"));
        const ColibriServerStatus s = ProbeColibriServer("http://127.0.0.1:8000/v1/", "", transport);
        EXPECT_TRUE(s.state == ColibriServerState::NotRunning);
        EXPECT_EQ(s.baseUrl, std::string("http://127.0.0.1:8000"));
        EXPECT_EQ(transport->Requests()[0].url, std::string("http://127.0.0.1:8000/health"));
    }
    {   // The port is bound, nothing answers: the model is loading.
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptError(TransportError(ErrorCode::Timeout, "timed out"));
        const ColibriServerStatus s = ProbeColibriServer("", "", transport);
        EXPECT_TRUE(s.state == ColibriServerState::Loading);
        EXPECT_EQ(s.baseUrl, std::string(kColibriDefaultBaseUrl));
    }
    {   // 503 while the engine starts again.
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptResponse(JsonResponse(503, json{{"status", "restarting"}}));
        const ColibriServerStatus s = ProbeColibriServer("", "", transport);
        EXPECT_TRUE(s.state == ColibriServerState::Restarting);
    }
    {   // vLLM on colibri's port is not colibri...
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptResponse(JsonResponse(200, json{{"status", "ok"}}, "uvicorn"));
        const ColibriServerStatus s = ProbeColibriServer("", "", transport);
        EXPECT_TRUE(s.state == ColibriServerState::NotColibri);
        EXPECT_TRUE(s.message.find("uvicorn") != std::string::npos);
    }
    {   // ... unless the address was given (a proxy may drop the header).
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptResponse(JsonResponse(200, json{{"status", "ok"}}, ""));
        transport->ScriptResponse(ModelsOf("glm-5.2-colibri"));
        const ColibriServerStatus s =
            ProbeColibriServer("https://llm.example.com", "", transport, 2000, /*requireColibri=*/false);
        EXPECT_TRUE(s.state == ColibriServerState::Ready);
        EXPECT_EQ(s.modelId, std::string("glm-5.2-colibri"));
    }
    {   // Ready: the served model, its context, pictures, tools.
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptResponse(HealthOk("inkling"));
        transport->ScriptResponse(ModelsOf("inkling-2-small-colibri", /*images=*/true));
        const ColibriServerStatus s = ProbeColibriServer("", "secret", transport);
        EXPECT_TRUE(s.state == ColibriServerState::Ready);
        EXPECT_EQ(s.modelId, std::string("inkling-2-small-colibri"));
        EXPECT_EQ(s.family, std::string("inkling"));
        EXPECT_EQ(s.contextTokens, int64_t(65536));
        EXPECT_EQ(s.maxTokens, int64_t(4096));
        EXPECT_TRUE(s.acceptsImages);
        EXPECT_TRUE(!s.supportsTools);   // Inkling answers tools with a 400
        EXPECT_EQ(transport->Requests()[1].url, std::string("http://127.0.0.1:8000/v1/models"));
        bool sentKey = false;
        for (const auto& h : transport->Requests()[1].headers) {
            if (h.first == "authorization" && h.second == "Bearer secret") sentKey = true;
        }
        EXPECT_TRUE(sentKey);
    }
    {   // Started with COLI_API_KEY, asked without it.
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptResponse(JsonResponse(200, json{{"status", "ok"}}));
        transport->ScriptResponse(JsonResponse(401, json{{"error", {{"message", "Invalid API key."}}}}));
        const ColibriServerStatus s = ProbeColibriServer("", "", transport);
        EXPECT_TRUE(s.state == ColibriServerState::Ready);
        EXPECT_TRUE(s.needsKey);
    }
    EXPECT_EQ(std::string(ColibriServerStateName(ColibriServerState::Loading)),
              std::string("Loading the model"));
}

// ===== the provider =====

void TestChatOnTheConfiguredServer() {
    TempSetup temp("chat");
    temp.Write("coli", "");
    temp.Write("setup.json", SetupJson(8123, PathToUtf8(temp.folder / "coli")).dump());

    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(HealthOk());
    transport->ScriptResponse(ModelsOf("qwen3.6-colibri"));
    transport->ScriptResponse(ChatCompletion("qwen3.6-colibri", "Ciao!"));

    auto llm = CreateColibriTextLLM(ConfigFor(temp), nullptr, transport);
    EXPECT_TRUE(llm != nullptr);
    // Construction asks nothing.
    EXPECT_EQ(transport->Requests().size(), size_t(0));

    ChatResponse resp = llm->Chat(Hello());
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.text, std::string("Ciao!"));

    const auto& requests = transport->Requests();
    EXPECT_EQ(requests.size(), size_t(3));
    EXPECT_EQ(requests[0].url, std::string("http://127.0.0.1:8123/health"));
    EXPECT_EQ(requests[1].url, std::string("http://127.0.0.1:8123/v1/models"));
    EXPECT_EQ(requests[2].url, std::string("http://127.0.0.1:8123/v1/chat/completions"));
    // colibri refuses a model it does not serve: the served one is sent.
    const json body = json::parse(requests[2].body);
    EXPECT_EQ(body["model"].get<std::string>(), std::string("qwen3.6-colibri"));
    // The adapter's own options do not reach colibri.
    EXPECT_TRUE(!body.contains("setup_home"));
    // A model reading its experts from the disk is given time.
    EXPECT_TRUE(requests[2].timeoutMs >= 30 * 60 * 1000);

    // Found once: the next call goes straight to the chat.
    transport->ScriptResponse(ChatCompletion("qwen3.6-colibri", "Di nuovo"));
    resp = llm->Chat(Hello());
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(transport->Requests().size(), size_t(4));

    // Capabilities: the one model, on this computer, with its context.
    const ProviderCapabilities caps = llm->GetCapabilities();
    EXPECT_EQ(caps.providerId, std::string("colibri"));
    EXPECT_EQ(caps.models.size(), size_t(1));
    EXPECT_EQ(caps.models[0].id, std::string("qwen3.6-colibri"));
    EXPECT_EQ(caps.models[0].displayName, std::string("Qwen3.6 35B-A3B (qwen3.6-colibri)"));
    EXPECT_EQ(caps.models[0].contextWindow, 65536);
    EXPECT_TRUE(caps.models[0].runsLocally);
    EXPECT_TRUE(caps.models[0].supportsTools);
    EXPECT_TRUE(!caps.supportsEmbeddings);
}

void TestNotRunningAndNotInstalled() {
    {   // Set up, not started.
        TempSetup temp("stopped");
        temp.Write("coli", "");
        temp.Write("setup.json", SetupJson(8124, PathToUtf8(temp.folder / "coli")).dump());
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptError(TransportError(ErrorCode::NetworkError, "connection refused"));
        auto llm = CreateColibriTextLLM(ConfigFor(temp), nullptr, transport);
        const ChatResponse resp = llm->Chat(Hello());
        EXPECT_TRUE(resp.error.code == ErrorCode::NetworkError);
        EXPECT_EQ(resp.error.providerCode, std::string("not-running"));
        EXPECT_TRUE(resp.error.message.find("coli start") != std::string::npos);
        EXPECT_TRUE(resp.error.message.find("8124") != std::string::npos);

        // Streaming ends on an Error event, at once.
        transport->ScriptError(TransportError(ErrorCode::NetworkError, "connection refused"));
        bool sawError = false;
        StreamHandle handle = llm->ChatStream(Hello(), [&](const StreamEvent& ev) {
            if (ev.kind == StreamEventKind::Error) sawError = true;
        });
        EXPECT_TRUE(sawError);
        EXPECT_TRUE(handle->IsDone());
    }
    {   // Never installed: say where it comes from.
        TempSetup temp("absent");
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptError(TransportError(ErrorCode::NetworkError, "connection refused"));
        auto llm = CreateColibriTextLLM(ConfigFor(temp), nullptr, transport);
        const ChatResponse resp = llm->Chat(Hello());
        EXPECT_EQ(resp.error.providerCode, std::string("not-installed"));
        EXPECT_TRUE(resp.error.message.find("github.com/JustVugg/colibri") != std::string::npos);
        // The default address is asked when there is no setup.
        EXPECT_EQ(transport->Requests()[0].url, std::string("http://127.0.0.1:8000/health"));
    }
    {   // Another server on the port.
        TempSetup temp("other");
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptResponse(JsonResponse(200, json{{"status", "ok"}}, "uvicorn"));
        auto llm = CreateColibriTextLLM(ConfigFor(temp), nullptr, transport);
        const ChatResponse resp = llm->Chat(Hello());
        EXPECT_TRUE(resp.error.code == ErrorCode::ProviderError);
        EXPECT_EQ(resp.error.providerCode, std::string("not-colibri"));
        // Nothing was sent to it.
        EXPECT_EQ(transport->Requests().size(), size_t(1));
    }
    {   // A key wanted and none given.
        TempSetup temp("key");
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptResponse(JsonResponse(200, json{{"status", "ok"}}));
        transport->ScriptResponse(JsonResponse(401, json{{"error", {{"message", "Invalid API key."}}}}));
        auto llm = CreateColibriTextLLM(ConfigFor(temp), nullptr, transport);
        const ChatResponse resp = llm->Chat(Hello());
        EXPECT_TRUE(resp.error.code == ErrorCode::AuthenticationFailed);
        EXPECT_EQ(resp.error.providerCode, std::string("needs-key"));
    }
}

void TestWaitsWhileLoading() {
    TempSetup temp("loading");
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptError(TransportError(ErrorCode::Timeout, "timed out"));   // loading
    transport->ScriptResponse(JsonResponse(503, json{{"status", "restarting"}}));
    transport->ScriptResponse(HealthOk());
    transport->ScriptResponse(ModelsOf("glm-5.3-flash-colibri"));
    transport->ScriptResponse(ChatCompletion("glm-5.3-flash-colibri", "pronto"));

    TextLLMConfig cfg = ConfigFor(temp);
    cfg.providerOptions["start_timeout_ms"] = int64_t(20000);
    auto llm = CreateColibriTextLLM(cfg, nullptr, transport);
    const ChatResponse resp = llm->Chat(Hello());
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.text, std::string("pronto"));
    EXPECT_EQ(transport->Requests().size(), size_t(5));

    // With no time to wait, a loading server is reported as such.
    auto transport2 = std::make_shared<ScriptedTransport>();
    transport2->ScriptError(TransportError(ErrorCode::Timeout, "timed out"));
    TextLLMConfig quick = ConfigFor(temp);
    quick.providerOptions["start_timeout_ms"] = int64_t(0);
    auto llm2 = CreateColibriTextLLM(quick, nullptr, transport2);
    const ChatResponse loading = llm2->Chat(Hello());
    EXPECT_TRUE(loading.error.code == ErrorCode::Timeout);
    EXPECT_EQ(loading.error.providerCode, std::string("loading"));
}

void TestLooksAgainAfterAFailure() {
    TempSetup temp("again");
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(HealthOk());
    transport->ScriptResponse(ModelsOf("qwen3.6-colibri"));
    transport->ScriptError(TransportError(ErrorCode::NetworkError, "connection reset"));
    auto llm = CreateColibriTextLLM(ConfigFor(temp), nullptr, transport);
    ChatResponse resp = llm->Chat(Hello());
    EXPECT_TRUE(resp.error.code == ErrorCode::NetworkError);

    // The user ran `coli setup` for another model and started it again.
    transport->ScriptResponse(HealthOk("glm"));
    transport->ScriptResponse(ModelsOf("glm-5.2-colibri"));
    transport->ScriptResponse(ChatCompletion("glm-5.2-colibri", "eccomi"));
    resp = llm->Chat(Hello());
    EXPECT_TRUE(resp.error.IsOk());
    const json body = json::parse(transport->Requests().back().body);
    EXPECT_EQ(body["model"].get<std::string>(), std::string("glm-5.2-colibri"));
}

void TestStreaming() {
    TempSetup temp("stream");
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(HealthOk());
    transport->ScriptResponse(ModelsOf("qwen3.6-colibri"));
    auto chunk = [](const json& delta) {
        TransportSseEvent ev;
        ev.data = json{{"choices", json::array({json{{"index", 0}, {"delta", delta}}})}}.dump();
        return ev;
    };
    TransportSseEvent done;
    done.data = "[DONE]";
    transport->ScriptSse({chunk(json{{"role", "assistant"}, {"content", ""}}),
                          chunk(json{{"content", "Ci"}}), chunk(json{{"content", "ao"}}), done});

    auto llm = CreateColibriTextLLM(ConfigFor(temp), nullptr, transport);
    std::string text;
    bool sawDone = false;
    llm->ChatStream(Hello(), [&](const StreamEvent& ev) {
        if (ev.kind == StreamEventKind::TextDelta) text += ev.textDelta;
        if (ev.kind == StreamEventKind::Done) sawDone = true;
    });
    EXPECT_EQ(text, std::string("Ciao"));
    EXPECT_TRUE(sawDone);
    const json body = json::parse(transport->Requests().back().body);
    EXPECT_EQ(body["model"].get<std::string>(), std::string("qwen3.6-colibri"));
    EXPECT_TRUE(body["stream"].get<bool>());
}

void TestExplicitBaseUrl() {
    TempSetup temp("explicit");
    auto transport = std::make_shared<ScriptedTransport>();
    // Behind a proxy that drops the Server header.
    transport->ScriptResponse(JsonResponse(200, json{{"status", "ok"}}, "nginx"));
    transport->ScriptResponse(ModelsOf("kimi-k3-colibri"));
    transport->ScriptResponse(ChatCompletion("kimi-k3-colibri", "ok"));
    TextLLMConfig cfg = ConfigFor(temp);
    cfg.baseUrl = "http://gpu-box.lan:9000/v1/";
    cfg.apiKey  = "local-secret";
    auto llm = CreateColibriTextLLM(cfg, nullptr, transport);
    const ChatResponse resp = llm->Chat(Hello());
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(transport->Requests()[0].url, std::string("http://gpu-box.lan:9000/health"));
    EXPECT_EQ(transport->Requests()[2].url,
              std::string("http://gpu-box.lan:9000/v1/chat/completions"));
    bool sentKey = false;
    for (const auto& h : transport->Requests()[2].headers) {
        if (h.second == "Bearer local-secret") sentKey = true;
    }
    EXPECT_TRUE(sentKey);
}

void TestRegistration() {
    bool listed = false;
    for (const std::string& id : ListTextLLMProviders()) {
        if (id == "colibri") listed = true;
    }
    EXPECT_TRUE(listed);
    // A translator through it, as through every text-LLM provider.
    listed = false;
    for (const std::string& id : ListTranslatorProviders()) {
        if (id == "colibri") listed = true;
    }
    EXPECT_TRUE(listed);
    EXPECT_TRUE(IsLocalProvider("colibri"));
}

void TestDefaultRoute() {
    // The default route takes colibri only where it is set up, so a
    // computer without it goes on to "qwen".
    TempSetup temp("route");
    TextLLMConfig cfg;
    cfg.providerOptions["setup_home"] = temp.Path();
    Error error;
    EXPECT_TRUE(!ColibriTakesDefaultRoute(cfg, &error));
    EXPECT_EQ(error.providerCode, std::string("not-installed"));

    temp.Write("coli", "");
    temp.Write("setup.json",
               SetupJson(8126, PathToUtf8(temp.folder / "coli"), "download").dump());
    error = {};
    EXPECT_TRUE(!ColibriTakesDefaultRoute(cfg, &error));
    EXPECT_TRUE(error.message.find("download") != std::string::npos);

    temp.Write("setup.json", SetupJson(8126, PathToUtf8(temp.folder / "coli")).dump());
    EXPECT_TRUE(ColibriTakesDefaultRoute(cfg, &error));
}

void TestProbeFor() {
    // The server a config points at, found as the provider finds it: what
    // an application shows while a request waits.
    TempSetup temp("probe-for");
    temp.Write("coli", "");
    temp.Write("setup.json", SetupJson(8127, PathToUtf8(temp.folder / "coli")).dump());
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptError(TransportError(ErrorCode::Timeout, "timed out"));
    ColibriServerStatus s = ProbeColibriServerFor(ConfigFor(temp), transport);
    EXPECT_TRUE(s.state == ColibriServerState::Loading);
    EXPECT_EQ(transport->Requests()[0].url, std::string("http://127.0.0.1:8127/health"));

    // A given address is asked whatever server answers there.
    TextLLMConfig cfg = ConfigFor(temp);
    cfg.baseUrl = "http://gpu-box.lan:9000/v1";
    transport->ScriptResponse(JsonResponse(200, json{{"status", "ok"}}, "nginx"));
    transport->ScriptResponse(ModelsOf("kimi-k3-colibri"));
    s = ProbeColibriServerFor(cfg, transport);
    EXPECT_TRUE(s.state == ColibriServerState::Ready);
    EXPECT_EQ(transport->Requests()[1].url, std::string("http://gpu-box.lan:9000/health"));
}

void TestChatPage() {
    ColibriSetup setup;
    ParseColibriSetup(SetupJson(8123, "/opt/colibri/c/coli").dump(), setup);
    EXPECT_EQ(setup.browserUrl, std::string("http://127.0.0.1:8913/"));
    EXPECT_EQ(ColibriChatPageCommand(setup),
              std::string("coli ui --port 8913 --backend http://127.0.0.1:8123"));
    {   // `coli start`: the page is there.
        auto transport = std::make_shared<ScriptedTransport>();
        TransportResponse page;
        page.statusCode = 200;
        page.headers    = {{"Content-Type", "text/html; charset=utf-8"}};
        page.body       = "<!doctype html><html><head><title>Colibr\xC3\xAC</title>";
        transport->ScriptResponse(page);
        EXPECT_TRUE(ColibriChatPageAnswers(setup, transport));
        EXPECT_EQ(transport->Requests()[0].url, std::string("http://127.0.0.1:8913/"));
        EXPECT_EQ(transport->Requests()[0].method, std::string("GET"));
    }
    {   // `coli serve`: nothing listens on the page's port.
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptError(TransportError(ErrorCode::NetworkError, "connection refused"));
        EXPECT_TRUE(!ColibriChatPageAnswers(setup, transport));
    }
    {   // Another program on that port.
        auto transport = std::make_shared<ScriptedTransport>();
        TransportResponse other;
        other.statusCode = 200;
        other.headers    = {{"Content-Type", "text/html"}};
        other.body       = "<html><title>Grafana</title></html>";
        transport->ScriptResponse(other);
        EXPECT_TRUE(!ColibriChatPageAnswers(setup, transport));
    }
    {   // colibri's defaults: the plain command; no address, no page.
        ColibriSetup defaults;
        ParseColibriSetup(SetupJson(8000, "/opt/colibri/c/coli").dump(), defaults);
        EXPECT_EQ(ColibriChatPageCommand(defaults), std::string("coli ui"));
        ColibriSetup none;
        auto transport = std::make_shared<ScriptedTransport>();
        EXPECT_TRUE(!ColibriChatPageAnswers(none, transport));
        EXPECT_TRUE(transport->Requests().empty());
    }
}

// ===== the launcher =====

// A stand-in for colibri's `coli`: it notes how it was called and answers
// as `coli start --json` does.
const char* kFakeLauncher =
    "import json, os, sys\n"
    "here = os.path.dirname(os.path.abspath(__file__))\n"
    "with open(os.path.join(here, 'calls.txt'), 'a') as f:\n"
    "    f.write(' '.join(sys.argv[1:]) + '|' + os.environ.get('COLI_SETUP_HOME', '') + '|' +\n"
    "            os.environ.get('COLI_COLOR', '') + '\\n')\n"
    "if sys.argv[1:2] == ['start']:\n"
    "    print(json.dumps({'state': 'loading'}))\n"
    "else:\n"
    "    print('\\x1b[32m  stopped\\x1b[0m the server on port 8125')\n";

std::vector<std::string> ReadCalls(const TempSetup& temp) {
    std::ifstream in(temp.folder / "calls.txt");
    std::vector<std::string> lines;
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    return lines;
}

void TestLauncher() {
    if (!ColibriCanRunLauncher()) {
        std::cout << "SKIP launcher: this build cannot run colibri's launcher\n";
        return;
    }
    TempSetup temp("launcher");
    temp.Write("coli", kFakeLauncher);
    temp.Write("setup.json", SetupJson(8125, PathToUtf8(temp.folder / "coli")).dump());
    ColibriSetup setup;
    EXPECT_TRUE(ReadColibriSetup(setup, nullptr, temp.Path()));

    const ColibriCommandResult start = StartColibriServer(setup);
    if (!start.ok && start.error.find("Python 3 was not found") != std::string::npos) {
        std::cout << "SKIP launcher: " << start.error << "\n";
        return;
    }
    EXPECT_TRUE(start.ok);
    const ColibriCommandResult stop = StopColibriServer(setup);
    EXPECT_TRUE(stop.ok);
    // Its colours are taken off what it printed.
    EXPECT_EQ(stop.output, std::string("stopped the server on port 8125"));

    const std::vector<std::string> calls = ReadCalls(temp);
    EXPECT_EQ(calls.size(), size_t(2));
    EXPECT_EQ(calls[0], "start --json --no-browser|" + temp.Path() + "|0");
    EXPECT_EQ(calls[1], "stop --port 8125|" + temp.Path() + "|0");

    // A setup that has not finished is not started.
    ColibriSetup pending = setup;
    pending.ready  = false;
    pending.status = "download";
    const ColibriCommandResult refused = StartColibriServer(pending);
    EXPECT_TRUE(!refused.ok);
    EXPECT_TRUE(refused.error.find("download") != std::string::npos);
    EXPECT_EQ(ReadCalls(temp).size(), size_t(2));

    // autostart: nothing answers, so the launcher starts it, and the
    // request waits until the model is in.
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptError(TransportError(ErrorCode::NetworkError, "connection refused"));
    transport->ScriptError(TransportError(ErrorCode::NetworkError, "connection refused"));
    transport->ScriptError(TransportError(ErrorCode::Timeout, "timed out"));
    transport->ScriptResponse(HealthOk());
    transport->ScriptResponse(ModelsOf("qwen3.6-colibri"));
    transport->ScriptResponse(ChatCompletion("qwen3.6-colibri", "avviato"));
    TextLLMConfig cfg = ConfigFor(temp);
    cfg.providerOptions["autostart"] = true;
    auto llm = CreateColibriTextLLM(cfg, nullptr, transport);
    const ChatResponse resp = llm->Chat(Hello());
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.text, std::string("avviato"));
    EXPECT_EQ(ReadCalls(temp).size(), size_t(3));
}

} // namespace

int main() {
    TestSetupHome();
    TestParseSetup();
    TestReadSetup();
    TestProbe();
    TestChatOnTheConfiguredServer();
    TestNotRunningAndNotInstalled();
    TestWaitsWhileLoading();
    TestLooksAgainAfterAFailure();
    TestStreaming();
    TestExplicitBaseUrl();
    TestRegistration();
    TestDefaultRoute();
    TestProbeFor();
    TestChatPage();
    TestLauncher();
    std::cout << "test_colibri_adapter: all passed\n";
    return 0;
}

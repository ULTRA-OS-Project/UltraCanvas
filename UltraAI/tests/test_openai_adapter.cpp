// UltraAI/tests/test_openai_adapter.cpp
// Exercises the OpenAI ITextLLM + IEmbeddings adapters offline through
// ScriptedTransport: Chat Completions serialization (messages, tool calls,
// tool results, same-role turns merged, sampling, structured output, Bearer
// auth), response parsing
// (text, tool calls, usage, finish reasons), provider error mapping, SSE
// chunk assembly ([DONE] sentinel, split tool-call arguments, usage chunk),
// the keyless-when-self-hosted rule, and the embeddings endpoint.
//
// Uses plain asserts so the test suite has no third-party dependency
// beyond the repo-vendored nlohmann/json (used to inspect recorded
// request bodies).

#include "UltraAIOpenAI.h"
#include "UltraAI.h"

#include <nlohmann/json.hpp>

#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraAI;
using nlohmann::json;

namespace {

#define EXPECT_TRUE(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " #cond " at " << __FILE__ << ":" \
                  << __LINE__ << std::endl; std::abort(); } \
} while (0)

#define EXPECT_EQ(a, b) do { \
    if (!((a) == (b))) { std::cerr << "FAIL: " #a " == " #b " at " \
                  << __FILE__ << ":" << __LINE__ << std::endl; std::abort(); } \
} while (0)

TextLLMConfig TestConfig() {
    TextLLMConfig cfg;
    cfg.providerId   = "openai";
    cfg.apiKey       = "sk-test-key";
    cfg.defaultModel = "gpt-5-mini";
    return cfg;
}

std::string FindHeader(const TransportRequest& req, const std::string& name) {
    for (const auto& kv : req.headers) {
        if (kv.first == name) return kv.second;
    }
    return {};
}

TransportResponse JsonResponse(int status, const json& body) {
    TransportResponse r;
    r.statusCode = status;
    r.headers    = {{"content-type", "application/json"}};
    r.body       = body.dump();
    return r;
}

json ChatCompletion(const std::string& id, const json& message,
                    const std::string& finishReason,
                    const json& usage = json()) {
    json j = {{"id", id}, {"model", "gpt-5-mini"},
              {"choices", json::array({json{
                  {"index", 0},
                  {"message", message},
                  {"finish_reason", finishReason}}})}};
    if (usage.is_object()) j["usage"] = usage;
    return j;
}

void TestRequestSerialization() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, ChatCompletion(
        "chatcmpl-1", json{{"role", "assistant"}, {"content", "hi"}}, "stop",
        json{{"prompt_tokens", 10}, {"completion_tokens", 2}})));

    auto llm = CreateOpenAITextLLM(TestConfig(), nullptr, transport);
    EXPECT_TRUE(llm != nullptr);

    ChatRequest req;
    req.model = "gpt-5";
    Message sys;  sys.role = Role::System;    sys.text = "Be terse.";
    Message user; user.role = Role::User;     user.text = "hello";
    Message asst; asst.role = Role::Assistant;
    ToolCall priorCall;
    priorCall.id = "call_1"; priorCall.name = "get_weather";
    priorCall.argumentsJson = R"({"location":"Paris"})";
    asst.toolCalls.push_back(priorCall);
    Message toolMsg; toolMsg.role = Role::Tool;
    toolMsg.toolCallId = "call_1"; toolMsg.text = "22C and sunny";
    req.messages = {sys, user, asst, toolMsg};

    ToolDefinition tool;
    tool.name = "get_weather";
    tool.description = "Get the weather";
    tool.parametersJsonSchema =
        R"({"type":"object","properties":{"location":{"type":"string"}},"required":["location"]})";
    req.tools.push_back(tool);
    req.toolChoice = ToolChoice::Auto;

    req.sampling.maxOutputTokens  = 512;
    req.sampling.temperature      = 0.5;
    req.sampling.seed             = 42;
    req.sampling.presencePenalty  = 0.1;
    req.sampling.frequencyPenalty = 0.2;
    req.sampling.stopSequences    = {"END"};

    req.responseFormat = ResponseFormat::JsonSchema;
    req.jsonSchema = R"({"type":"object","properties":{"answer":{"type":"string"}}})";

    ChatResponse resp = llm->Chat(req);
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.text, std::string("hi"));
    EXPECT_EQ(resp.finishReason, FinishReason::Stop);
    EXPECT_EQ(resp.usage.inputTokens, 10);
    EXPECT_EQ(resp.id, std::string("chatcmpl-1"));

    EXPECT_EQ(transport->Requests().size(), static_cast<size_t>(1));
    const TransportRequest& sent = transport->Requests()[0];
    EXPECT_EQ(sent.method, std::string("POST"));
    EXPECT_EQ(sent.url,
              std::string("https://api.openai.com/v1/chat/completions"));
    EXPECT_EQ(FindHeader(sent, "authorization"),
              std::string("Bearer sk-test-key"));

    json body = json::parse(sent.body);
    EXPECT_EQ(body["model"], std::string("gpt-5"));
    EXPECT_EQ(body["max_completion_tokens"], 512);
    EXPECT_EQ(body["temperature"], 0.5);
    EXPECT_EQ(body["seed"], 42);
    EXPECT_EQ(body["presence_penalty"], 0.1);
    EXPECT_EQ(body["frequency_penalty"], 0.2);
    EXPECT_EQ(body["stop"][0], std::string("END"));

    // Unlike Anthropic there is no system lift: all four messages ride in
    // the messages array with their native roles.
    EXPECT_EQ(body["messages"].size(), static_cast<size_t>(4));
    EXPECT_EQ(body["messages"][0]["role"], std::string("system"));
    EXPECT_EQ(body["messages"][0]["content"], std::string("Be terse."));
    EXPECT_EQ(body["messages"][1]["role"], std::string("user"));
    EXPECT_EQ(body["messages"][1]["content"], std::string("hello"));
    EXPECT_EQ(body["messages"][2]["role"], std::string("assistant"));
    EXPECT_EQ(body["messages"][2]["tool_calls"][0]["id"], std::string("call_1"));
    EXPECT_EQ(body["messages"][2]["tool_calls"][0]["function"]["name"],
              std::string("get_weather"));
    EXPECT_TRUE(!body["messages"][2].contains("content"));
    EXPECT_EQ(body["messages"][3]["role"], std::string("tool"));
    EXPECT_EQ(body["messages"][3]["tool_call_id"], std::string("call_1"));
    EXPECT_EQ(body["messages"][3]["content"], std::string("22C and sunny"));

    EXPECT_EQ(body["tools"][0]["type"], std::string("function"));
    EXPECT_EQ(body["tools"][0]["function"]["name"], std::string("get_weather"));
    EXPECT_TRUE(body["tools"][0]["function"]["parameters"].is_object());
    EXPECT_TRUE(!body.contains("tool_choice"));   // Auto is the API default

    EXPECT_EQ(body["response_format"]["type"], std::string("json_schema"));
    EXPECT_TRUE(body["response_format"]["json_schema"]["schema"].is_object());
    EXPECT_TRUE(!body.contains("stream"));
}

// Two user turns in a row reach the wire as one user message (and two
// assistant turns as one), so a server whose chat template demands
// alternating roles accepts the history; tool results stay separate.
void TestConsecutiveSameRoleTurnsMerge() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, ChatCompletion(
        "chatcmpl-m", json{{"role", "assistant"}, {"content", "ok"}}, "stop")));
    auto llm = CreateOpenAITextLLM(TestConfig(), nullptr, transport);
    EXPECT_TRUE(llm != nullptr);

    ChatRequest req;
    Message u1; u1.role = Role::User; u1.text = "who are you?";
    Message u2; u2.role = Role::User; u2.text = "who are you?";
    Message a1; a1.role = Role::Assistant; a1.text = "A model.";
    Message a2; a2.role = Role::Assistant;
    ToolCall call; call.id = "call_1"; call.name = "lookup";
    call.argumentsJson = "{}";
    a2.toolCalls.push_back(call);
    Message t1; t1.role = Role::Tool; t1.toolCallId = "call_1"; t1.text = "r1";
    Message t2; t2.role = Role::Tool; t2.toolCallId = "call_2"; t2.text = "r2";
    // A multimodal user turn after a text one: the text becomes the first
    // part of the merged content, the image follows it.
    Message u3; u3.role = Role::User; u3.text = "look";
    Message u4; u4.role = Role::User;
    ImagePart img; img.mimeType = "image/png"; img.bytes = {1, 2, 3};
    u4.parts.push_back(img);
    // A turn from a named speaker is a different speaker: not merged.
    Message u5; u5.role = Role::User; u5.text = "me too"; u5.name = "bob";
    req.messages = {u1, u2, a1, a2, t1, t2, u3, u4, u5};

    ChatResponse resp = llm->Chat(req);
    EXPECT_TRUE(resp.error.IsOk());

    json body = json::parse(transport->Requests()[0].body);
    const json& msgs = body["messages"];
    EXPECT_EQ(msgs.size(), static_cast<size_t>(6));
    EXPECT_EQ(msgs[0]["role"], std::string("user"));
    EXPECT_EQ(msgs[0]["content"], std::string("who are you?\n\nwho are you?"));
    EXPECT_EQ(msgs[1]["role"], std::string("assistant"));
    EXPECT_EQ(msgs[1]["content"], std::string("A model."));
    EXPECT_EQ(msgs[1]["tool_calls"][0]["id"], std::string("call_1"));
    EXPECT_EQ(msgs[2]["role"], std::string("tool"));
    EXPECT_EQ(msgs[2]["tool_call_id"], std::string("call_1"));
    EXPECT_EQ(msgs[3]["role"], std::string("tool"));
    EXPECT_EQ(msgs[3]["tool_call_id"], std::string("call_2"));
    EXPECT_EQ(msgs[4]["role"], std::string("user"));
    EXPECT_TRUE(msgs[4]["content"].is_array());
    EXPECT_EQ(msgs[4]["content"].size(), static_cast<size_t>(2));
    EXPECT_EQ(msgs[4]["content"][0]["type"], std::string("text"));
    EXPECT_EQ(msgs[4]["content"][0]["text"], std::string("look"));
    EXPECT_EQ(msgs[4]["content"][1]["type"], std::string("image_url"));
    EXPECT_EQ(msgs[5]["role"], std::string("user"));
    EXPECT_EQ(msgs[5]["name"], std::string("bob"));
    EXPECT_EQ(msgs[5]["content"], std::string("me too"));
}

void TestToolCallResponse() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, ChatCompletion(
        "chatcmpl-2",
        json{{"role", "assistant"}, {"content", nullptr},
             {"tool_calls", json::array({json{
                 {"id", "call_9"}, {"type", "function"},
                 {"function", {{"name", "get_weather"},
                               {"arguments", R"({"location":"Berlin"})"}}}}})}},
        "tool_calls",
        json{{"prompt_tokens", 30}, {"completion_tokens", 15},
             {"prompt_tokens_details", {{"cached_tokens", 12}}}})));

    auto llm = CreateOpenAITextLLM(TestConfig(), nullptr, transport);
    ChatRequest req;
    Message m; m.role = Role::User; m.text = "weather in berlin?";
    req.messages.push_back(m);

    ChatResponse resp = llm->Chat(req);
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.finishReason, FinishReason::ToolCalls);
    EXPECT_EQ(resp.toolCalls.size(), static_cast<size_t>(1));
    EXPECT_EQ(resp.toolCalls[0].id, std::string("call_9"));
    EXPECT_EQ(resp.toolCalls[0].name, std::string("get_weather"));
    json args = json::parse(resp.toolCalls[0].argumentsJson);
    EXPECT_EQ(args["location"], std::string("Berlin"));
    EXPECT_EQ(resp.usage.cachedInputTokens, 12);

    // Default model applies when the request leaves it empty.
    json body = json::parse(transport->Requests()[0].body);
    EXPECT_EQ(body["model"], std::string("gpt-5-mini"));
}

void TestProviderErrorMapping() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(429, json{
        {"error", {{"type", "rate_limit_error"},
                   {"message", "Too many requests"}}}}));
    transport->ScriptResponse(JsonResponse(401, json{
        {"error", {{"type", "invalid_request_error"},
                   {"code", "invalid_api_key"},
                   {"message", "Incorrect API key provided"}}}}));
    transport->ScriptResponse(JsonResponse(429, json{
        {"error", {{"type", "insufficient_quota"},
                   {"code", "insufficient_quota"},
                   {"message", "You exceeded your current quota"}}}}));

    auto llm = CreateOpenAITextLLM(TestConfig(), nullptr, transport);
    ChatRequest req;
    Message m; m.role = Role::User; m.text = "hi";
    req.messages.push_back(m);

    ChatResponse r1 = llm->Chat(req);
    EXPECT_EQ(r1.error.code, ErrorCode::RateLimited);
    EXPECT_TRUE(r1.error.message.find("Too many requests") != std::string::npos);

    ChatResponse r2 = llm->Chat(req);
    EXPECT_EQ(r2.error.code, ErrorCode::AuthenticationFailed);
    EXPECT_EQ(r2.error.providerCode, std::string("invalid_api_key"));

    ChatResponse r3 = llm->Chat(req);
    EXPECT_EQ(r3.error.code, ErrorCode::QuotaExceeded);
}

void TestMissingModel() {
    auto transport = std::make_shared<ScriptedTransport>();
    TextLLMConfig cfg;
    cfg.apiKey = "sk-test-key";              // no defaultModel
    auto llm = CreateOpenAITextLLM(cfg, nullptr, transport);

    ChatRequest req;                          // no model either
    Message m; m.role = Role::User; m.text = "hi";
    req.messages.push_back(m);
    ChatResponse resp = llm->Chat(req);
    EXPECT_EQ(resp.error.code, ErrorCode::InvalidRequest);
    EXPECT_TRUE(transport->Requests().empty());
}

void TestStreaming() {
    auto transport = std::make_shared<ScriptedTransport>();

    auto chunk = [](const json& data) {
        TransportSseEvent ev;
        ev.data = data.dump();
        return ev;
    };
    auto deltaChunk = [&chunk](const json& delta) {
        return chunk(json{{"choices", json::array({json{
            {"index", 0}, {"delta", delta}}})}});
    };
    TransportSseEvent doneSentinel;
    doneSentinel.data = "[DONE]";

    std::vector<TransportSseEvent> script = {
        deltaChunk(json{{"role", "assistant"}, {"content", ""}}),
        deltaChunk(json{{"content", "Hel"}}),
        deltaChunk(json{{"content", "lo"}}),
        deltaChunk(json{{"tool_calls", json::array({json{
            {"index", 0}, {"id", "call_s1"},
            {"function", {{"name", "lookup"}, {"arguments", ""}}}}})}}),
        deltaChunk(json{{"tool_calls", json::array({json{
            {"index", 0},
            {"function", {{"arguments", "{\"q\":"}}}}})}}),
        deltaChunk(json{{"tool_calls", json::array({json{
            {"index", 0},
            {"function", {{"arguments", "\"cats\"}"}}}}})}}),
        chunk(json{{"choices", json::array({json{
            {"index", 0}, {"delta", json::object()},
            {"finish_reason", "tool_calls"}}})}}),
        // include_usage: final chunk with empty choices carries usage.
        chunk(json{{"choices", json::array()},
                   {"usage", {{"prompt_tokens", 25},
                              {"completion_tokens", 40}}}}),
        doneSentinel,
    };
    transport->ScriptSse(script);

    auto llm = CreateOpenAITextLLM(TestConfig(), nullptr, transport);
    ChatRequest req;
    Message m; m.role = Role::User; m.text = "stream please";
    req.messages.push_back(m);

    std::string text;
    ToolCall finishedCall;
    bool sawUsage = false, sawDone = false;
    FinishReason finish = FinishReason::Unknown;
    TokenUsage finalUsage;

    StreamHandle handle = llm->ChatStream(req, [&](const StreamEvent& ev) {
        switch (ev.kind) {
            case StreamEventKind::TextDelta:     text += ev.textDelta; break;
            case StreamEventKind::ToolCallDelta: break;
            case StreamEventKind::ToolCallEnd:   finishedCall = ev.toolCallDelta; break;
            case StreamEventKind::UsageUpdate:   sawUsage = true; break;
            case StreamEventKind::Done:
                sawDone = true; finish = ev.finishReason; finalUsage = ev.usage;
                break;
            case StreamEventKind::Error:
                std::cerr << "unexpected stream error: " << ev.error.message
                          << std::endl;
                std::abort();
        }
    });

    EXPECT_TRUE(handle != nullptr);
    EXPECT_TRUE(handle->IsDone());          // ScriptedTransport runs inline
    EXPECT_EQ(text, std::string("Hello"));
    EXPECT_EQ(finishedCall.id, std::string("call_s1"));
    EXPECT_EQ(finishedCall.name, std::string("lookup"));
    json args = json::parse(finishedCall.argumentsJson);
    EXPECT_EQ(args["q"], std::string("cats"));
    EXPECT_TRUE(sawUsage);
    EXPECT_TRUE(sawDone);
    EXPECT_EQ(finish, FinishReason::ToolCalls);
    EXPECT_EQ(finalUsage.inputTokens, 25);
    EXPECT_EQ(finalUsage.outputTokens, 40);

    // The streamed request carries stream=true and asks for the usage chunk.
    json body = json::parse(transport->Requests()[0].body);
    EXPECT_TRUE(body["stream"].get<bool>());
    EXPECT_TRUE(body["stream_options"]["include_usage"].get<bool>());
}

// Hosted Qwen sends the id and the name of a streamed tool call empty after
// the first chunk; the finished call still carries both.
void TestStreamedToolCallKeepsItsId() {
    auto toolChunk = [](const json& call) {
        TransportSseEvent ev;
        ev.data = json{{"choices", json::array({json{
            {"index", 0},
            {"delta", {{"tool_calls", json::array({call})}}}}})}}.dump();
        return ev;
    };
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptSse({
        toolChunk(json{{"index", 0}, {"id", "call_q1"},
                       {"function", {{"name", "lookup"},
                                     {"arguments", "{\"q\":"}}}}),
        toolChunk(json{{"index", 0}, {"id", ""},
                       {"function", {{"name", ""},
                                     {"arguments", "\"cats\"}"}}}})});

    auto llm = CreateOpenAITextLLM(TestConfig(), nullptr, transport);
    ChatRequest req;
    Message m; m.role = Role::User; m.text = "stream please";
    req.messages.push_back(m);

    ToolCall finished;
    llm->ChatStream(req, [&](const StreamEvent& ev) {
        if (ev.kind == StreamEventKind::ToolCallEnd) finished = ev.toolCallDelta;
    });
    EXPECT_EQ(finished.id, std::string("call_q1"));
    EXPECT_EQ(finished.name, std::string("lookup"));
    EXPECT_EQ(finished.argumentsJson, std::string(R"({"q":"cats"})"));
}

// The endpoints bring their own "/v1", so a base URL copied along with one
// reaches the same address.
void TestBaseUrlWithVersion() {
    const std::string wanted =
        "https://host.example/compatible-mode/v1/chat/completions";
    for (const char* base : {"https://host.example/compatible-mode",
                             "https://host.example/compatible-mode/",
                             "https://host.example/compatible-mode/v1",
                             "https://host.example/compatible-mode/v1/"}) {
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptResponse(JsonResponse(200, ChatCompletion(
            "c", json{{"role", "assistant"}, {"content", "hi"}}, "stop")));
        TextLLMConfig cfg = TestConfig();
        cfg.baseUrl = base;
        auto llm = CreateOpenAITextLLM(cfg, nullptr, transport);
        ChatRequest req;
        Message m; m.role = Role::User; m.text = "hi";
        req.messages.push_back(m);
        EXPECT_TRUE(llm->Chat(req).error.IsOk());
        EXPECT_EQ(transport->Requests()[0].url, wanted);
    }
}

// A byte that is not UTF-8 reaches the wire as U+FFFD instead of throwing.
void TestInvalidUtf8() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, ChatCompletion(
        "c", json{{"role", "assistant"}, {"content", "hi"}}, "stop")));
    transport->ScriptResponse(JsonResponse(200, json{
        {"data", json::array({json{{"index", 0}, {"embedding", {0.5}}}})}}));

    ChatRequest req;
    Message m; m.role = Role::User; m.text = "Gr\xFC dich";
    req.messages.push_back(m);
    EXPECT_TRUE(CreateOpenAITextLLM(TestConfig(), nullptr, transport)
                    ->Chat(req).error.IsOk());
    EmbeddingRequest embed;
    embed.input = {"Gr\xFC dich"};
    EXPECT_TRUE(CreateOpenAIEmbeddings(TestConfig(), nullptr, transport)
                    ->Embed(embed).error.IsOk());
    const std::string replaced = "Gr\xEF\xBF\xBD dich";
    EXPECT_EQ(json::parse(transport->Requests()[0].body)["messages"][0]["content"],
              replaced);
    EXPECT_EQ(json::parse(transport->Requests()[1].body)["input"][0], replaced);
}

// ---------------------------------------------------------------------
// Ollama: draft_num_predict (OllamaChat.h). Its /v1/chat/completions drops
// the parameter, so a request that needs it goes to /api/chat.
// ---------------------------------------------------------------------

TextLLMConfig OllamaConfig(const std::string& model) {
    TextLLMConfig cfg;
    cfg.providerId   = "openai";
    cfg.baseUrl      = "http://localhost:11434/v1";
    cfg.defaultModel = model;
    return cfg;
}

json OllamaVersion() { return json{{"version", "0.40.26"}}; }

ChatRequest Ask(const std::string& text) {
    ChatRequest req;
    Message m; m.role = Role::User; m.text = text;
    req.messages.push_back(m);
    return req;
}

void TestOllamaQwen4DraftsNothing() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, OllamaVersion()));
    const json reply = {
        {"model", "qwen4:35b-a3b"},
        {"message", {{"role", "assistant"}, {"content", "hello"},
                     {"thinking", "they greet me"}}},
        {"done", true}, {"done_reason", "stop"},
        {"prompt_eval_count", 11}, {"prompt_eval_cached_count", 4},
        {"eval_count", 7}};
    transport->ScriptResponse(JsonResponse(200, reply));
    transport->ScriptResponse(JsonResponse(200, reply));

    auto llm = CreateOpenAITextLLM(OllamaConfig("qwen4:35b-a3b"), nullptr, transport);
    ChatRequest req = Ask("hi");
    req.sampling.temperature     = 0.5;
    req.sampling.maxOutputTokens = 64;
    req.sampling.stopSequences   = {"END"};
    ChatResponse resp = llm->Chat(req);
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.text, std::string("hello"));
    EXPECT_EQ(resp.finishReason, FinishReason::Stop);
    EXPECT_EQ(resp.usage.inputTokens, 11);
    EXPECT_EQ(resp.usage.cachedInputTokens, 4);
    EXPECT_EQ(resp.usage.outputTokens, 7);

    const auto& requests = transport->Requests();
    EXPECT_EQ(requests.size(), size_t(2));
    EXPECT_EQ(requests[0].method, std::string("GET"));
    EXPECT_EQ(requests[0].url, std::string("http://localhost:11434/api/version"));
    EXPECT_EQ(requests[1].url, std::string("http://localhost:11434/api/chat"));
    const json body = json::parse(requests[1].body);
    EXPECT_EQ(body["stream"], false);
    EXPECT_EQ(body["messages"][0]["content"], "hi");
    EXPECT_EQ(body["options"]["draft_num_predict"], 0);
    EXPECT_EQ(body["options"]["temperature"], 0.5);
    EXPECT_EQ(body["options"]["num_predict"], 64);
    EXPECT_EQ(body["options"]["stop"], json::array({"END"}));
    EXPECT_TRUE(!body.contains("think"));

    // Asked once whether it is Ollama; the parameter goes with every request.
    EXPECT_TRUE(llm->Chat(req).error.IsOk());
    EXPECT_EQ(requests.size(), size_t(3));
    EXPECT_EQ(json::parse(requests[2].body)["options"]["draft_num_predict"], 0);
}

void TestOllamaDraftOption() {
    const json reply = {{"message", {{"role", "assistant"}, {"content", "ok"}}},
                        {"done", true}};
    // The caller's number wins over the one for Qwen4, the request's over the
    // configuration's; other parameters travel along, and what /api/chat has
    // a field for goes there.
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, OllamaVersion()));
    for (int i = 0; i < 2; ++i) transport->ScriptResponse(JsonResponse(200, reply));
    TextLLMConfig cfg = OllamaConfig("hf.co/unsloth/Qwen4-35B-A3B-GGUF:Q4_K_M");
    cfg.providerOptions["draft_num_predict"] = int64_t{4};
    cfg.providerOptions["num_ctx"]           = int64_t{16384};
    cfg.providerOptions["keep_alive"]        = std::string("30m");
    cfg.providerOptions["reasoning_effort"]  = std::string("none");
    auto llm = CreateOpenAITextLLM(cfg, nullptr, transport);
    ChatRequest req = Ask("hi");
    EXPECT_EQ(llm->Chat(req).text, std::string("ok"));
    req.options["draft_num_predict"] = int64_t{2};
    EXPECT_EQ(llm->Chat(req).text, std::string("ok"));
    json body = json::parse(transport->Requests()[1].body);
    EXPECT_EQ(body["options"]["draft_num_predict"], 4);
    EXPECT_EQ(body["options"]["num_ctx"], 16384);
    EXPECT_EQ(body["keep_alive"], "30m");
    EXPECT_EQ(body["think"], false);
    EXPECT_TRUE(!body["options"].contains("keep_alive"));
    body = json::parse(transport->Requests()[2].body);
    EXPECT_EQ(body["options"]["draft_num_predict"], 2);

    // Any model, once the caller sets it.
    auto other = std::make_shared<ScriptedTransport>();
    other->ScriptResponse(JsonResponse(200, OllamaVersion()));
    other->ScriptResponse(JsonResponse(200, reply));
    TextLLMConfig gemma = OllamaConfig("gemma4:26b");
    gemma.providerOptions["draft_num_predict"] = int64_t{0};
    EXPECT_TRUE(CreateOpenAITextLLM(gemma, nullptr, other)->Chat(req).error.IsOk());
    EXPECT_EQ(other->Requests()[1].url, std::string("http://localhost:11434/api/chat"));
}

void TestDraftOnlyWhereItApplies() {
    const json completion = ChatCompletion(
        "c", json{{"role", "assistant"}, {"content", "hi"}}, "stop");
    // Another model on Ollama: /v1 as before, and nothing is asked first.
    auto plain = std::make_shared<ScriptedTransport>();
    plain->ScriptResponse(JsonResponse(200, completion));
    EXPECT_TRUE(CreateOpenAITextLLM(OllamaConfig("qwen3:8b"), nullptr, plain)
                    ->Chat(Ask("hi")).error.IsOk());
    EXPECT_EQ(plain->Requests().size(), size_t(1));
    EXPECT_EQ(plain->Requests()[0].url,
              std::string("http://localhost:11434/v1/chat/completions"));

    // Qwen4 on a server that is not Ollama (vLLM, llama.cpp): /v1, asked once.
    auto vllm = std::make_shared<ScriptedTransport>();
    vllm->ScriptResponse(JsonResponse(404, json{{"detail", "Not Found"}}));
    vllm->ScriptResponse(JsonResponse(200, completion));
    vllm->ScriptResponse(JsonResponse(200, completion));
    auto llm = CreateOpenAITextLLM(OllamaConfig("Qwen/Qwen4-35B-A3B"), nullptr, vllm);
    EXPECT_TRUE(llm->Chat(Ask("hi")).error.IsOk());
    EXPECT_TRUE(llm->Chat(Ask("hi")).error.IsOk());
    EXPECT_EQ(vllm->Requests().size(), size_t(3));
    EXPECT_EQ(vllm->Requests()[2].url,
              std::string("http://localhost:11434/v1/chat/completions"));
    EXPECT_TRUE(!json::parse(vllm->Requests()[2].body).contains("draft_num_predict"));

    // Nor is a number of the caller's own sent there: OpenAI's API refuses a
    // field it does not know.
    auto own = std::make_shared<ScriptedTransport>();
    own->ScriptResponse(JsonResponse(404, json{{"detail", "Not Found"}}));
    own->ScriptResponse(JsonResponse(200, completion));
    auto four = OllamaConfig("qwen3:8b");
    four.providerOptions["draft_num_predict"] = int64_t{4};
    EXPECT_TRUE(CreateOpenAITextLLM(four, nullptr, own)->Chat(Ask("hi")).error.IsOk());
    EXPECT_EQ(own->Requests().size(), size_t(2));
    EXPECT_TRUE(!json::parse(own->Requests()[1].body).contains("draft_num_predict"));

    // The hosted API is never asked.
    auto hosted = std::make_shared<ScriptedTransport>();
    hosted->ScriptResponse(JsonResponse(200, completion));
    ChatRequest req = Ask("hi");
    req.model = "qwen4";
    EXPECT_TRUE(CreateOpenAITextLLM(TestConfig(), nullptr, hosted)->Chat(req).error.IsOk());
    EXPECT_EQ(hosted->Requests().size(), size_t(1));
}

void TestOllamaToolsAndPictures() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, OllamaVersion()));
    transport->ScriptResponse(JsonResponse(200, json{
        {"message", {{"role", "assistant"}, {"content", ""},
                     {"tool_calls", json::array({json{
                         {"id", "call_x"},
                         {"function", {{"index", 0}, {"name", "get_weather"},
                                       {"arguments", {{"city", "Berlin"}}}}}}})}}},
        {"done", true}, {"done_reason", "stop"}}));
    auto llm = CreateOpenAITextLLM(OllamaConfig("qwen4"), nullptr, transport);

    ChatRequest req = Ask("What is this?");
    ImagePart image;
    image.bytes    = {'a', 'b', 'c'};
    image.mimeType = "image/png";
    req.messages[0].parts.push_back(image);
    Message call; call.role = Role::Assistant;
    call.toolCalls.push_back(ToolCall{"call_1", "look", R"({"zoom":2})"});
    req.messages.push_back(call);
    Message result; result.role = Role::Tool;
    result.toolCallId = "call_1"; result.text = "a map";
    req.messages.push_back(result);
    req.tools.push_back(ToolDefinition{"get_weather", "Weather",
        R"({"type":"object","properties":{"city":{"type":"string"}}})"});
    req.responseFormat = ResponseFormat::JsonSchema;
    req.jsonSchema     = R"({"type":"object"})";

    ChatResponse resp = llm->Chat(req);
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.finishReason, FinishReason::ToolCalls);
    EXPECT_EQ(resp.toolCalls.size(), size_t(1));
    EXPECT_EQ(resp.toolCalls[0].id, std::string("call_x"));
    EXPECT_EQ(resp.toolCalls[0].argumentsJson, std::string(R"({"city":"Berlin"})"));

    const json body = json::parse(transport->Requests()[1].body);
    EXPECT_EQ(body["messages"][0]["content"], "What is this?");
    EXPECT_EQ(body["messages"][0]["images"], json::array({"YWJj"}));
    EXPECT_EQ(body["messages"][1]["tool_calls"][0]["function"]["arguments"]["zoom"], 2);
    EXPECT_EQ(body["messages"][2]["tool_name"], "look");
    EXPECT_EQ(body["messages"][2]["tool_call_id"], "call_1");
    EXPECT_EQ(body["tools"][0]["function"]["name"], "get_weather");
    EXPECT_EQ(body["format"]["type"], "object");

    // A picture by its address is refused before anything is sent.
    ChatRequest byUrl = Ask("What is this?");
    ImagePart remote; remote.url = "https://example.com/a.png";
    byUrl.messages[0].parts.push_back(remote);
    EXPECT_EQ(llm->Chat(byUrl).error.code, ErrorCode::InvalidRequest);
    EXPECT_EQ(transport->Requests().size(), size_t(2));
}

TransportResponse RawResponse(int status, const std::string& body) {
    TransportResponse r;
    r.statusCode = status;
    r.body       = body;
    return r;
}

// Hands a reply over in pieces of a few bytes, as a network may.
class ChoppingTransport : public ScriptedTransport {
public:
    CancelFn ByteStream(const TransportRequest& request, ByteChunkCallback onChunk,
                        SseCompleteCallback onComplete) override {
        return ScriptedTransport::ByteStream(
            request,
            [onChunk](const std::string& body) {
                for (size_t i = 0; i < body.size(); i += 5) onChunk(body.substr(i, 5));
            },
            std::move(onComplete));
    }
};

void TestOllamaStreaming() {
    auto transport = std::make_shared<ChoppingTransport>();
    transport->ScriptResponse(JsonResponse(200, OllamaVersion()));
    // The last line without its newline.
    transport->ScriptResponse(RawResponse(200,
        "{\"message\":{\"role\":\"assistant\",\"content\":\"\",\"thinking\":\"hm\"},\"done\":false}\n"
        "{\"message\":{\"role\":\"assistant\",\"content\":\"Gr\xC3\xBC\"},\"done\":false}\n"
        "{\"message\":{\"role\":\"assistant\",\"content\":\" dich\"},\"done\":false}\n"
        "{\"message\":{\"role\":\"assistant\",\"content\":\"\",\"tool_calls\":[{\"function\":"
        "{\"name\":\"look\",\"arguments\":{\"zoom\":2}}}]},\"done\":false}\n"
        "{\"message\":{\"role\":\"assistant\",\"content\":\"\"},\"done\":true,"
        "\"done_reason\":\"stop\",\"prompt_eval_count\":3,\"eval_count\":9}"));
    // Refused; broken off by an error; broken off without one.
    transport->ScriptResponse(JsonResponse(404, json{{"error", "model 'qwen4' not found"}}));
    transport->ScriptResponse(RawResponse(200,
        "{\"message\":{\"content\":\"a\"},\"done\":false}\n{\"error\":\"out of memory\"}\n"));
    transport->ScriptResponse(RawResponse(200,
        "{\"message\":{\"content\":\"a\"},\"done\":false}\n"));

    auto llm = CreateOpenAITextLLM(OllamaConfig("qwen4"), nullptr, transport);
    std::string text;
    std::vector<StreamEvent> events;
    const auto collect = [&](const StreamEvent& ev) {
        text += ev.textDelta;
        events.push_back(ev);
    };
    StreamHandle handle = llm->ChatStream(Ask("hi"), collect);
    EXPECT_TRUE(handle->IsDone());
    EXPECT_EQ(text, std::string("Gr\xC3\xBC dich"));
    EXPECT_EQ(json::parse(transport->Requests()[1].body)["stream"], true);
    EXPECT_EQ(json::parse(transport->Requests()[1].body)["options"]["draft_num_predict"], 0);
    EXPECT_EQ(events.back().kind, StreamEventKind::Done);
    EXPECT_EQ(events.back().finishReason, FinishReason::ToolCalls);
    EXPECT_EQ(events.back().usage.outputTokens, 9);
    int ended = 0;
    for (const auto& ev : events) {
        if (ev.kind != StreamEventKind::ToolCallEnd) continue;
        ++ended;
        EXPECT_EQ(ev.toolCallDelta.name, std::string("look"));
        EXPECT_EQ(ev.toolCallDelta.argumentsJson, std::string(R"({"zoom":2})"));
        EXPECT_TRUE(!ev.toolCallDelta.id.empty());
    }
    EXPECT_EQ(ended, 1);

    const auto lastError = [&] {
        events.clear();
        llm->ChatStream(Ask("hi"), collect);
        EXPECT_EQ(events.back().kind, StreamEventKind::Error);
        return events.back().error;
    };
    Error error = lastError();
    EXPECT_EQ(error.code, ErrorCode::ModelNotFound);
    EXPECT_TRUE(error.message.find("'qwen4' not found") != std::string::npos);
    EXPECT_EQ(lastError().message, std::string("out of memory"));
    EXPECT_EQ(lastError().code, ErrorCode::ProviderError);
}

void TestStreamTerminalError() {
    auto transport = std::make_shared<ScriptedTransport>();
    Error rate;
    rate.code = ErrorCode::RateLimited;
    transport->ScriptSse({}, rate, 429);

    auto llm = CreateOpenAITextLLM(TestConfig(), nullptr, transport);
    ChatRequest req;
    Message m; m.role = Role::User; m.text = "hi";
    req.messages.push_back(m);

    bool sawError = false;
    llm->ChatStream(req, [&](const StreamEvent& ev) {
        if (ev.kind == StreamEventKind::Error) {
            sawError = true;
            EXPECT_EQ(ev.error.code, ErrorCode::RateLimited);
        }
    });
    EXPECT_TRUE(sawError);
}

void TestMissingCredentials() {
    // Against the hosted API a key is mandatory...
    auto transport = std::make_shared<ScriptedTransport>();
    TextLLMConfig cfg;                       // no apiKey, no vault ref
    cfg.defaultModel = "gpt-5-mini";
    auto llm = CreateOpenAITextLLM(cfg, nullptr, transport);
    EXPECT_TRUE(llm != nullptr);

    ChatRequest req;
    Message m; m.role = Role::User; m.text = "hi";
    req.messages.push_back(m);
    ChatResponse resp = llm->Chat(req);
    EXPECT_EQ(resp.error.code, ErrorCode::AuthenticationFailed);
    EXPECT_TRUE(transport->Requests().empty());   // never reached the wire
}

void TestKeylessSelfHosted() {
    // ...but a custom baseUrl (Ollama / vLLM / llama.cpp server) runs
    // keyless: the request goes out with no Authorization header.
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, ChatCompletion(
        "chatcmpl-3", json{{"role", "assistant"}, {"content", "local hi"}},
        "stop")));

    TextLLMConfig cfg;
    cfg.baseUrl      = "http://localhost:11434/";
    cfg.defaultModel = "llama3.2";
    auto llm = CreateOpenAITextLLM(cfg, nullptr, transport);

    ChatRequest req;
    Message m; m.role = Role::User; m.text = "hi";
    req.messages.push_back(m);
    ChatResponse resp = llm->Chat(req);
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.text, std::string("local hi"));

    const TransportRequest& sent = transport->Requests()[0];
    EXPECT_EQ(sent.url,
              std::string("http://localhost:11434/v1/chat/completions"));
    EXPECT_EQ(FindHeader(sent, "authorization"), std::string(""));
}

void TestFactoryRegistration() {
    bool textHasOpenAI = false;
    for (const auto& p : ListTextLLMProviders()) {
        if (p == "openai") textHasOpenAI = true;
    }
    EXPECT_TRUE(textHasOpenAI);

    bool embedsHasOpenAI = false;
    for (const auto& p : ListEmbeddingsProviders()) {
        if (p == "openai") embedsHasOpenAI = true;
    }
    EXPECT_TRUE(embedsHasOpenAI);
}

// ---------------------------------------------------------------------
// Embeddings
// ---------------------------------------------------------------------

EmbeddingsConfig EmbedConfig() {
    EmbeddingsConfig cfg;
    cfg.providerId   = "openai";
    cfg.apiKey       = "sk-test-key";
    cfg.defaultModel = "text-embedding-3-small";
    return cfg;
}

void TestEmbeddings() {
    auto transport = std::make_shared<ScriptedTransport>();
    // Entries deliberately out of order: placement must follow "index".
    transport->ScriptResponse(JsonResponse(200, json{
        {"object", "list"},
        {"model", "text-embedding-3-small"},
        {"data", json::array({
            json{{"object", "embedding"}, {"index", 1},
                 {"embedding", json::array({0.0, 1.0})}},
            json{{"object", "embedding"}, {"index", 0},
                 {"embedding", json::array({1.0, 0.0})}}})},
        {"usage", {{"prompt_tokens", 8}, {"total_tokens", 8}}}}));

    auto embeds = CreateOpenAIEmbeddings(EmbedConfig(), nullptr, transport);
    EXPECT_TRUE(embeds != nullptr);

    EmbeddingRequest req;
    req.input      = {"first", "second"};
    req.dimensions = 2;
    EmbeddingResponse resp = embeds->Embed(req);
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.embeddings.size(), static_cast<size_t>(2));
    EXPECT_EQ(resp.embeddings[0].values[0], 1.0f);
    EXPECT_EQ(resp.embeddings[1].values[1], 1.0f);
    EXPECT_EQ(resp.usage.inputTokens, 8);
    EXPECT_TRUE(IEmbeddings::CosineSimilarity(resp.embeddings[0],
                                              resp.embeddings[1]) < 0.001);

    const TransportRequest& sent = transport->Requests()[0];
    EXPECT_EQ(sent.url, std::string("https://api.openai.com/v1/embeddings"));
    EXPECT_EQ(FindHeader(sent, "authorization"),
              std::string("Bearer sk-test-key"));
    json body = json::parse(sent.body);
    EXPECT_EQ(body["model"], std::string("text-embedding-3-small"));
    EXPECT_EQ(body["input"].size(), static_cast<size_t>(2));
    EXPECT_EQ(body["input"][1], std::string("second"));
    EXPECT_EQ(body["dimensions"], 2);
    EXPECT_EQ(body["encoding_format"], std::string("float"));
}

void TestEmbeddingsDefaultModel() {
    // Hosted API + no model anywhere -> text-embedding-3-small.
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, json{
        {"model", "text-embedding-3-small"},
        {"data", json::array({json{{"index", 0},
            {"embedding", json::array({1.0})}}})}}));
    EmbeddingsConfig hosted;
    hosted.apiKey = "sk-test-key";           // no defaultModel
    auto embeds = CreateOpenAIEmbeddings(hosted, nullptr, transport);
    EmbeddingRequest req;
    req.input = {"text"};
    EXPECT_TRUE(embeds->Embed(req).error.IsOk());
    json body = json::parse(transport->Requests()[0].body);
    EXPECT_EQ(body["model"], std::string("text-embedding-3-small"));

    // A self-hosted server has no safe fallback: model stays required.
    auto transport2 = std::make_shared<ScriptedTransport>();
    EmbeddingsConfig selfHosted;
    selfHosted.baseUrl = "http://localhost:11434";
    auto local = CreateOpenAIEmbeddings(selfHosted, nullptr, transport2);
    EXPECT_EQ(local->Embed(req).error.code, ErrorCode::InvalidRequest);
    EXPECT_TRUE(transport2->Requests().empty());
}

void TestEmbeddingsErrors() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(401, json{
        {"error", {{"type", "invalid_request_error"},
                   {"code", "invalid_api_key"},
                   {"message", "Incorrect API key provided"}}}}));

    auto embeds = CreateOpenAIEmbeddings(EmbedConfig(), nullptr, transport);

    EmbeddingRequest empty;                    // no input
    EmbeddingResponse r1 = embeds->Embed(empty);
    EXPECT_EQ(r1.error.code, ErrorCode::InvalidRequest);
    EXPECT_TRUE(transport->Requests().empty());

    EmbeddingRequest req;
    req.input = {"text"};
    EmbeddingResponse r2 = embeds->Embed(req);
    EXPECT_EQ(r2.error.code, ErrorCode::AuthenticationFailed);
}

} // namespace

int main() {
    TestRequestSerialization();
    TestConsecutiveSameRoleTurnsMerge();
    TestToolCallResponse();
    TestProviderErrorMapping();
    TestMissingModel();
    TestStreaming();
    TestStreamedToolCallKeepsItsId();
    TestBaseUrlWithVersion();
    TestInvalidUtf8();
    TestOllamaQwen4DraftsNothing();
    TestOllamaDraftOption();
    TestDraftOnlyWhereItApplies();
    TestOllamaToolsAndPictures();
    TestOllamaStreaming();
    TestStreamTerminalError();
    TestMissingCredentials();
    TestKeylessSelfHosted();
    TestFactoryRegistration();
    TestEmbeddings();
    TestEmbeddingsDefaultModel();
    TestEmbeddingsErrors();
    std::cout << "test_openai_adapter: all checks passed" << std::endl;
    return 0;
}

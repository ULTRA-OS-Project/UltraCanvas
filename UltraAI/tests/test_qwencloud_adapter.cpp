// UltraAI/tests/test_qwencloud_adapter.cpp
// Exercises the hosted Qwen adapters offline through ScriptedTransport: the
// two surfaces' addresses from every form a base URL is written in, the key
// that is always needed, chat with its default model and service error codes,
// embeddings in batches of ten, image generation and editing with the
// download, speech synthesis for both model families (one-shot and
// streamed), speech recognition, and factory registration.
//
// Uses plain asserts so the test suite has no third-party dependency
// beyond the repo-vendored nlohmann/json (used to inspect recorded
// request bodies).

#include "UltraAIQwenCloud.h"
#include "UltraAIBase64.h"
#include "UltraAI.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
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

const std::string kHost = "https://dashscope-intl.aliyuncs.com";
const std::string kGeneration =
    "/api/v1/services/aigc/multimodal-generation/generation";
const std::string kSynthesizer = "/api/v1/services/audio/tts/SpeechSynthesizer";

TransportResponse JsonResponse(int status, const json& body) {
    TransportResponse r;
    r.statusCode = status;
    r.headers    = {{"content-type", "application/json"}};
    r.body       = body.dump();
    return r;
}

TransportResponse FileResponse(const std::string& type, const std::string& body) {
    TransportResponse r;
    r.statusCode = 200;
    r.headers    = {{"Content-Type", type}};
    r.body       = body;
    return r;
}

TransportSseEvent Sse(const json& data) {
    TransportSseEvent event;
    event.data = data.dump();
    return event;
}

std::string FindHeader(const TransportRequest& req, const std::string& name) {
    for (const auto& kv : req.headers) {
        if (kv.first == name) return kv.second;
    }
    return {};
}

ProviderConfig TestConfig() {
    ProviderConfig cfg;
    cfg.providerId = "qwen-cloud";
    cfg.apiKey     = "sk-test";
    return cfg;
}

std::vector<uint8_t> Bytes(const std::string& text) {
    return std::vector<uint8_t>(text.begin(), text.end());
}

std::string Text(const std::vector<uint8_t>& bytes) {
    return std::string(bytes.begin(), bytes.end());
}

ChatRequest Ask(const std::string& text) {
    ChatRequest request;
    Message message;
    message.role = Role::User;
    message.text = text;
    request.messages.push_back(message);
    return request;
}

json ChatAnswer(const std::string& text) {
    return json{{"id", "chatcmpl-1"}, {"model", "qwen3.8-flash"},
                {"choices", json::array({json{
                    {"message", {{"role", "assistant"}, {"content", text},
                                 {"reasoning_content", "thinking ..."}}},
                    {"finish_reason", "stop"}}})},
                {"usage", {{"prompt_tokens", 7}, {"completion_tokens", 3}}}};
}

json ImageAnswer(const std::vector<std::string>& urls) {
    json content = json::array();
    for (const std::string& url : urls) content.push_back(json{{"image", url}});
    return json{{"output", {{"choices", json::array({json{
                    {"finish_reason", "stop"},
                    {"message", {{"role", "assistant"},
                                 {"content", content}}}}})}}},
                {"usage", {{"image_count", urls.size()}}},
                {"request_id", "r-1"}};
}

// ---------------------------------------------------------------------

void TestChat() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, ChatAnswer("Guten Tag")));

    auto llm = CreateQwenCloudTextLLM(TestConfig(), nullptr, transport);
    EXPECT_TRUE(llm != nullptr);
    EXPECT_TRUE(llm->RawProvider() == nullptr);   // nothing asked yet

    ChatRequest request = Ask("Say hello in German");
    ImagePart picture;
    picture.bytes    = Bytes("PNG");
    picture.mimeType = "image/png";
    request.messages[0].parts.push_back(picture);
    request.sampling.maxOutputTokens   = 200;
    request.options["enable_thinking"] = false;

    ChatResponse resp = llm->Chat(request);
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.text, std::string("Guten Tag"));
    EXPECT_EQ(resp.usage.inputTokens, 7);
    EXPECT_TRUE(llm->RawProvider() != nullptr);

    const TransportRequest& sent = transport->Requests()[0];
    EXPECT_EQ(sent.url, kHost + "/compatible-mode/v1/chat/completions");
    EXPECT_EQ(FindHeader(sent, "authorization"), std::string("Bearer sk-test"));
    json body = json::parse(sent.body);
    EXPECT_EQ(body["model"], std::string("qwen3.8-flash"));
    EXPECT_EQ(body["enable_thinking"], false);
    EXPECT_EQ(body["max_completion_tokens"], 200);
    EXPECT_EQ(body["messages"][0]["content"][1]["type"], std::string("image_url"));
}

// The host is found in every form the service's documentation prints it.
void TestAddresses() {
    for (const char* base : {"https://dashscope.aliyuncs.com",
                             "https://dashscope.aliyuncs.com/",
                             "https://dashscope.aliyuncs.com/compatible-mode",
                             "https://dashscope.aliyuncs.com/compatible-mode/v1",
                             "https://dashscope.aliyuncs.com/compatible-mode/v1/",
                             "https://dashscope.aliyuncs.com/api/v1"}) {
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptResponse(JsonResponse(200, ChatAnswer("hi")));
        transport->ScriptResponse(JsonResponse(200, json{{"output", {{"text", "hi"}}}}));

        ProviderConfig cfg = TestConfig();
        cfg.baseUrl = base;
        EXPECT_TRUE(CreateQwenCloudTextLLM(cfg, nullptr, transport)
                        ->Chat(Ask("hi")).error.IsOk());
        TranscribeRequest listen;
        listen.audio.url = "https://example.com/a.mp3";
        EXPECT_TRUE(CreateQwenCloudSpeechToText(cfg, nullptr, transport)
                        ->Transcribe(listen).error.IsOk());
        EXPECT_EQ(transport->Requests()[0].url,
                  std::string("https://dashscope.aliyuncs.com/compatible-mode/"
                              "v1/chat/completions"));
        EXPECT_EQ(transport->Requests()[1].url,
                  "https://dashscope.aliyuncs.com" + kGeneration);
    }
}

// The hosted service always needs a key: without one nothing is sent.
void TestMissingKey() {
    auto transport = std::make_shared<ScriptedTransport>();
    ProviderConfig cfg;
    cfg.providerId = "qwen-cloud";

    auto llm = CreateQwenCloudTextLLM(cfg, nullptr, transport);
    EXPECT_EQ(llm->Chat(Ask("hi")).error.code, ErrorCode::AuthenticationFailed);
    bool sawError = false;
    StreamHandle handle = llm->ChatStream(Ask("hi"), [&](const StreamEvent& ev) {
        sawError = ev.kind == StreamEventKind::Error &&
                   ev.error.code == ErrorCode::AuthenticationFailed;
    });
    EXPECT_TRUE(sawError && handle->IsDone());

    EmbeddingRequest embed;
    embed.input = {"a"};
    EXPECT_EQ(CreateQwenCloudEmbeddings(cfg, nullptr, transport)
                  ->Embed(embed).error.code, ErrorCode::AuthenticationFailed);
    ImageGenRequest draw;
    draw.prompt = "a kettle";
    EXPECT_EQ(CreateQwenCloudImageGen(cfg, nullptr, transport)
                  ->Generate(draw).error.code, ErrorCode::AuthenticationFailed);
    SpeakRequest say;
    say.text = "hello";
    EXPECT_EQ(CreateQwenCloudTextToSpeech(cfg, nullptr, transport)
                  ->Speak(say).error.code, ErrorCode::AuthenticationFailed);
    TranscribeRequest listen;
    listen.audio.url = "https://example.com/a.mp3";
    EXPECT_EQ(CreateQwenCloudSpeechToText(cfg, nullptr, transport)
                  ->Transcribe(listen).error.code,
              ErrorCode::AuthenticationFailed);
    EXPECT_TRUE(transport->Requests().empty());
}

// The compatible surface's codes say more than its HTTP status and type.
void TestChatErrors() {
    struct Case { int status; const char* code; ErrorCode expected; };
    for (const Case& c : {Case{400, "data_inspection_failed", ErrorCode::ContentFiltered},
                          Case{400, "Arrearage", ErrorCode::QuotaExceeded},
                          Case{401, "invalid_api_key", ErrorCode::AuthenticationFailed},
                          Case{404, "model_not_found", ErrorCode::ModelNotFound},
                          Case{429, "limit_requests", ErrorCode::RateLimited}}) {
        const json body = {{"error", {{"code", c.code}, {"message", "no"},
                                      {"type", "invalid_request_error"}}}};
        auto transport = std::make_shared<ScriptedTransport>();
        transport->ScriptResponse(JsonResponse(c.status, body));
        auto llm = CreateQwenCloudTextLLM(TestConfig(), nullptr, transport);
        const ChatResponse resp = llm->Chat(Ask("hi"));
        EXPECT_EQ(resp.error.code, c.expected);
        EXPECT_EQ(resp.error.providerCode, std::string(c.code));
    }
}

void TestChatStream() {
    auto delta = [](const json& d) {
        return Sse(json{{"choices", json::array({json{
            {"index", 0}, {"delta", d}, {"finish_reason", nullptr}}})},
            {"usage", nullptr}});
    };
    TransportSseEvent end;
    end.data = "[DONE]";

    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptSse({delta(json{{"content", nullptr}, {"reasoning_content", "hm"}}),
                          delta(json{{"content", "Gu"}}),
                          delta(json{{"content", "ten"}}), end});
    transport->ScriptSse({Sse(json{{"error", {{"code", "data_inspection_failed"},
                                              {"message", "refused"}}}})});

    auto llm = CreateQwenCloudTextLLM(TestConfig(), nullptr, transport);
    std::string text;
    bool done = false;
    llm->ChatStream(Ask("hi"), [&](const StreamEvent& ev) {
        if (ev.kind == StreamEventKind::TextDelta) text += ev.textDelta;
        if (ev.kind == StreamEventKind::Done) done = true;
    });
    EXPECT_EQ(text, std::string("Guten"));   // the reasoning is not the answer
    EXPECT_TRUE(done);

    ErrorCode code = ErrorCode::Ok;
    llm->ChatStream(Ask("hi"), [&](const StreamEvent& ev) {
        if (ev.kind == StreamEventKind::Error) code = ev.error.code;
    });
    EXPECT_EQ(code, ErrorCode::ContentFiltered);
}

void TestChatCapabilities() {
    ProviderConfig cfg = TestConfig();
    auto first = [](const ProviderConfig& c) {
        auto llm = CreateQwenCloudTextLLM(
            c, nullptr, std::make_shared<ScriptedTransport>());
        const ProviderCapabilities caps = llm->GetCapabilities();
        EXPECT_EQ(caps.providerId, std::string("qwen-cloud"));
        for (size_t i = 0; i < caps.models.size(); ++i) {
            EXPECT_TRUE(!caps.models[i].runsLocally);
            for (size_t j = i + 1; j < caps.models.size(); ++j) {
                EXPECT_TRUE(caps.models[i].id != caps.models[j].id);
            }
        }
        return caps.models.at(0);
    };
    EXPECT_EQ(first(cfg).id, std::string("qwen3.8-flash"));
    cfg.defaultModel = "qwen4-max";
    EXPECT_EQ(first(cfg).id, std::string("qwen4-max"));
    EXPECT_EQ(first(cfg).contextWindow, 1000000);
    cfg.defaultModel = "qwen-next-year";
    EXPECT_EQ(first(cfg).id, std::string("qwen-next-year"));
    EXPECT_EQ(first(cfg).contextWindow, 0);
}

// ---------------------------------------------------------------------

json EmbeddingAnswer(int count, float first) {
    json data = json::array();
    for (int i = 0; i < count; ++i) {
        data.push_back(json{{"index", i}, {"embedding", {first + i, 0.5}}});
    }
    return json{{"model", "text-embedding-v4"}, {"data", data},
                {"usage", {{"prompt_tokens", count}}}};
}

void TestEmbeddingsInBatches() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, EmbeddingAnswer(10, 0)));
    transport->ScriptResponse(JsonResponse(200, EmbeddingAnswer(2, 10)));
    auto embeddings = CreateQwenCloudEmbeddings(TestConfig(), nullptr, transport);

    EmbeddingRequest request;
    for (int i = 0; i < 12; ++i) request.input.push_back("t" + std::to_string(i));
    request.dimensions = 256;
    const EmbeddingResponse resp = embeddings->Embed(request);
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.embeddings.size(), size_t(12));
    for (size_t i = 0; i < 12; ++i) {
        EXPECT_EQ(resp.embeddings[i].values[0], static_cast<float>(i));
    }
    EXPECT_EQ(resp.usage.inputTokens, 12);

    const auto& requests = transport->Requests();
    EXPECT_EQ(requests.size(), size_t(2));
    EXPECT_EQ(requests[0].url, kHost + "/compatible-mode/v1/embeddings");
    json one = json::parse(requests[0].body), two = json::parse(requests[1].body);
    EXPECT_EQ(one["model"], std::string("text-embedding-v4"));
    EXPECT_EQ(one["dimensions"], 256);
    EXPECT_EQ(one["input"].size(), size_t(10));
    EXPECT_EQ(two["input"], json::array({"t10", "t11"}));

    // An error in a later batch gives no half answer.
    transport->ScriptResponse(JsonResponse(200, EmbeddingAnswer(10, 0)));
    transport->ScriptResponse(JsonResponse(429, json{{"error", {
        {"code", "limit_requests"}, {"message", "slow down"}}}}));
    const EmbeddingResponse failed = embeddings->Embed(request);
    EXPECT_EQ(failed.error.code, ErrorCode::RateLimited);
    EXPECT_TRUE(failed.embeddings.empty());
}

// ---------------------------------------------------------------------

void TestImageGeneration() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, ImageAnswer(
        {"http://dashscope-result.oss.aliyuncs.com/a.png?Signature=x",
         "https://cdn.example/b"})));
    transport->ScriptResponse(FileResponse("application/octet-stream",
                                           "\x89PNG\r\n first"));
    transport->ScriptResponse(FileResponse("image/webp; q=1", "second"));

    auto gen = CreateQwenCloudImageGen(TestConfig(), nullptr, transport);
    ImageGenRequest request;
    request.prompt         = "a kettle boiling";
    request.negativePrompt = "people";
    request.width          = 1792;
    request.height         = 1024;
    request.count          = 2;
    request.seed           = 42;
    request.options["prompt_extend"] = false;

    const ImageGenResponse resp = gen->Generate(request);
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.model, std::string("qwen-image-3.0"));
    EXPECT_EQ(resp.images.size(), size_t(2));
    EXPECT_EQ(resp.images[0].image.mimeType, std::string("image/png"));
    EXPECT_EQ(Text(resp.images[0].image.bytes), std::string("\x89PNG\r\n first"));
    EXPECT_EQ(resp.images[1].image.mimeType, std::string("image/webp"));
    EXPECT_EQ(resp.images[0].seed, uint64_t(42));
    EXPECT_EQ(resp.usage.units, 2);

    const auto& requests = transport->Requests();
    EXPECT_EQ(requests.size(), size_t(3));
    EXPECT_EQ(requests[0].url, kHost + kGeneration);
    EXPECT_EQ(requests[0].timeoutMs, 300000);
    json body = json::parse(requests[0].body);
    EXPECT_EQ(body["input"]["messages"][0]["role"], std::string("user"));
    EXPECT_EQ(body["input"]["messages"][0]["content"],
              json::array({json{{"text", "a kettle boiling"}}}));
    EXPECT_EQ(body["parameters"], (json{{"n", 2}, {"size", "1792*1024"},
                                        {"negative_prompt", "people"},
                                        {"seed", 42}, {"prompt_extend", false}}));

    // The storage is another host: https, and never the key.
    EXPECT_EQ(requests[1].method, std::string("GET"));
    EXPECT_EQ(requests[1].url, std::string(
        "https://dashscope-result.oss.aliyuncs.com/a.png?Signature=x"));
    EXPECT_TRUE(FindHeader(requests[1], "authorization").empty());
}

void TestImageEditing() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, ImageAnswer({"https://cdn.example/a"})));

    ProviderConfig cfg = TestConfig();
    cfg.timeoutMs = 5000;   // the caller's own value stands
    auto gen = CreateQwenCloudImageGen(cfg, nullptr, transport);
    ImageGenRequest request;
    request.mode        = ImageGenMode::ImageToImage;
    request.prompt      = "make the kettle red";
    request.returnAsUrl = true;
    MediaBlob source;
    source.bytes    = Bytes("JPG");
    source.mimeType = "image/jpeg";
    request.sourceImage = source;
    ControlImage reference;
    reference.image.url = "https://example.com/red.png";
    request.controlImages.push_back(reference);

    const ImageGenResponse resp = gen->Generate(request);
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.images[0].image.url, std::string("https://cdn.example/a"));
    EXPECT_TRUE(resp.images[0].image.bytes.empty());
    EXPECT_EQ(transport->Requests().size(), size_t(1));   // nothing downloaded
    EXPECT_EQ(transport->Requests()[0].timeoutMs, 5000);
    json content = json::parse(transport->Requests()[0].body)
                       ["input"]["messages"][0]["content"];
    EXPECT_EQ(content, json::array({
        json{{"image", Base64DataUrl("image/jpeg", source.bytes)}},
        json{{"image", "https://example.com/red.png"}},
        json{{"text", "make the kettle red"}}}));

    // What the API has no equivalent for is refused, not dropped.
    auto expect = [&](const ImageGenRequest& r, ErrorCode code) {
        EXPECT_EQ(gen->Generate(r).error.code, code);
    };
    ImageGenRequest bad = request;
    bad.sourceImage.reset();
    expect(bad, ErrorCode::InvalidRequest);
    bad = request;
    bad.maskImage = source;
    expect(bad, ErrorCode::UnsupportedFormat);
    bad = request;
    bad.mode = ImageGenMode::Upscale;
    expect(bad, ErrorCode::UnsupportedFormat);
    bad = request;
    bad.controlImages[0].type = ControlType::Pose;
    expect(bad, ErrorCode::UnsupportedFormat);
    bad = request;
    bad.prompt.clear();
    expect(bad, ErrorCode::InvalidRequest);
    EXPECT_EQ(transport->Requests().size(), size_t(1));
}

void TestImageErrors() {
    auto transport = std::make_shared<ScriptedTransport>();
    auto gen = CreateQwenCloudImageGen(TestConfig(), nullptr, transport);
    ImageGenRequest request;
    request.prompt = "a kettle";

    // The native surface's envelope, with an HTTP error and inside a 200.
    transport->ScriptResponse(JsonResponse(400, json{
        {"code", "DataInspectionFailed"}, {"message", "refused"},
        {"request_id", "r"}}));
    ImageGenResponse resp = gen->Generate(request);
    EXPECT_EQ(resp.error.code, ErrorCode::ContentFiltered);
    EXPECT_EQ(resp.error.message, std::string("refused"));
    EXPECT_EQ(resp.error.providerCode, std::string("DataInspectionFailed"));
    transport->ScriptResponse(JsonResponse(200, json{
        {"code", "Throttling.RateQuota"}, {"message", "slow down"}}));
    EXPECT_EQ(gen->Generate(request).error.code, ErrorCode::RateLimited);

    transport->ScriptResponse(JsonResponse(200, ImageAnswer({})));
    EXPECT_EQ(gen->Generate(request).error.code, ErrorCode::ProviderError);

    // A picture that cannot be fetched is not the key's fault.
    transport->ScriptResponse(JsonResponse(200, ImageAnswer({"https://cdn.example/a"})));
    transport->ScriptResponse(FileResponse("application/xml", "<Error/>"));
    TransportResponse refused;
    refused.statusCode = 403;
    transport->ScriptResponse(JsonResponse(200, ImageAnswer({"https://cdn.example/a"})));
    transport->ScriptResponse(refused);
    EXPECT_TRUE(gen->Generate(request).error.IsOk());
    resp = gen->Generate(request);
    EXPECT_EQ(resp.error.code, ErrorCode::ProviderError);
    EXPECT_TRUE(resp.images.empty());

    // The job form reports the same error.
    transport->ScriptResponse(JsonResponse(500, json{{"code", "InternalError"},
                                                     {"message", "sorry"}}));
    std::vector<ImageJobEventKind> kinds;
    StreamHandle handle = gen->GenerateJob(request, [&](const ImageJobEvent& ev) {
        kinds.push_back(ev.kind);
    });
    EXPECT_TRUE(handle->IsDone());
    EXPECT_TRUE((kinds == std::vector<ImageJobEventKind>{
        ImageJobEventKind::Queued, ImageJobEventKind::Error}));
}

// ---------------------------------------------------------------------

void TestSpeech() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, json{
        {"output", {{"audio", {{"url", "http://x.oss-ap.aliyuncs.com/a.mp3"},
                               {"duration", 1.5}}}}},
        {"usage", {{"characters", 11}}}}));
    transport->ScriptResponse(FileResponse("audio/mpeg", "MP3"));

    auto tts = CreateQwenCloudTextToSpeech(TestConfig(), nullptr, transport);
    SpeakRequest request;
    request.text         = "Grüß dich!";
    request.language     = "de-CH";
    request.style        = "speak calmly";
    request.speed        = 3.0;     // over the service's limit of 2
    request.pitch        = 12.0;    // an octave up is a ratio of 2
    request.volume       = 0.5;
    request.sampleRateHz = 22050;

    const SpeakResponse resp = tts->Speak(request);
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(Text(resp.audio.bytes), std::string("MP3"));
    EXPECT_EQ(resp.audio.mimeType, std::string("audio/mpeg"));
    EXPECT_EQ(resp.durationSec, 1.5);
    EXPECT_EQ(resp.usage.units, 11);

    const auto& requests = transport->Requests();
    EXPECT_EQ(requests[0].url, kHost + kSynthesizer);
    EXPECT_TRUE(FindHeader(requests[0], "x-dashscope-sse").empty());
    json body = json::parse(requests[0].body);
    EXPECT_EQ(body["model"], std::string("qwen-audio-3.1-tts-flash"));
    EXPECT_EQ(body["input"], (json{
        {"text", "Grüß dich!"}, {"voice", "longanhuan_v3.1"},
        {"format", "mp3"}, {"sample_rate", 22050}, {"rate", 2.0},
        {"pitch", 2.0}, {"volume", 25}, {"instruction", "speak calmly"},
        {"language_hints", json::array({"de"})}}));
    EXPECT_EQ(requests[1].url, std::string("https://x.oss-ap.aliyuncs.com/a.mp3"));
    EXPECT_TRUE(FindHeader(requests[1], "authorization").empty());

    // A plain request says nothing about the voice's own settings.
    transport->ScriptResponse(JsonResponse(200, json{
        {"output", {{"audio", {{"url", "https://cdn.example/a"}}}}}}));
    transport->ScriptResponse(FileResponse("audio/mpeg", "MP3"));
    SpeakRequest plain;
    plain.text    = "Grüß dich!";
    plain.voiceId = "my-voice";
    EXPECT_EQ(tts->Speak(plain).usage.units, 10);   // characters, not bytes
    EXPECT_EQ(json::parse(requests[2].body)["input"],
              (json{{"text", "Grüß dich!"}, {"voice", "my-voice"},
                    {"format", "mp3"}}));

    // A byte that is not UTF-8 does not throw.
    transport->ScriptResponse(JsonResponse(200, json{
        {"output", {{"audio", {{"url", "https://cdn.example/a"}}}}}}));
    transport->ScriptResponse(FileResponse("audio/mpeg", "MP3"));
    plain.text = "Gr\xFC\xDF dich!";
    EXPECT_TRUE(tts->Speak(plain).error.IsOk());
}

void TestSpeechQwen3() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, json{
        {"output", {{"finish_reason", "stop"},
                    {"audio", {{"data", ""}, {"url", "https://cdn.example/a.wav"}}}}}}));
    transport->ScriptResponse(FileResponse("audio/wav", "RIFF"));

    ProviderConfig cfg = TestConfig();
    cfg.defaultModel = "qwen3-tts-flash";
    auto tts = CreateQwenCloudTextToSpeech(cfg, nullptr, transport);
    const auto voices = tts->ListVoices();
    EXPECT_EQ(voices.size(), size_t(4));
    EXPECT_EQ(voices[0].id, std::string("Cherry"));

    SpeakRequest request;
    request.text     = "hello";
    request.language = "en-GB";
    request.format   = TtsAudioFormat::Wav;
    EXPECT_TRUE(tts->Speak(request).error.IsOk());
    EXPECT_EQ(transport->Requests()[0].url, kHost + kGeneration);
    EXPECT_EQ(json::parse(transport->Requests()[0].body)["input"],
              (json{{"text", "hello"}, {"voice", "Cherry"},
                    {"language_type", "English"}}));

    request.format = TtsAudioFormat::Mp3;
    EXPECT_EQ(tts->Speak(request).error.code, ErrorCode::UnsupportedFormat);
}

void TestSpeechStream() {
    auto part = [](const std::string& bytes) {
        return Sse(json{{"output", {{"type", "sentence-synthesis"},
                                    {"audio", {{"data", Base64Encode(bytes)}}}}}});
    };
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptSse({
        Sse(json{{"output", {{"type", "sentence-begin"}, {"sentence", {{"index", 0}}}}}}),
        part("one "), part("two"),
        Sse(json{{"output", {{"finish_reason", "stop"},
                             {"audio", {{"data", ""}, {"url", "https://x/a"}}}}}})});
    transport->ScriptSse({part("one "),
                          Sse(json{{"code", "Throttling"}, {"message", "slow"}})});
    transport->ScriptSse({});

    auto tts = CreateQwenCloudTextToSpeech(TestConfig(), nullptr, transport);
    SpeakRequest request;
    request.text   = "one two";
    request.format = TtsAudioFormat::PcmS16Le;

    auto run = [&](std::string& audio) {
        TtsStreamEvent last;
        int terminals = 0;
        StreamHandle handle = tts->SpeakStream(request, [&](const TtsStreamEvent& ev) {
            if (ev.kind == TtsStreamEventKind::AudioChunk) {
                audio += Text(ev.audioChunk);
                return;
            }
            last = ev;
            ++terminals;
        });
        EXPECT_TRUE(handle->IsDone());
        EXPECT_EQ(terminals, 1);
        return last;
    };

    std::string audio;
    EXPECT_EQ(run(audio).kind, TtsStreamEventKind::Done);
    EXPECT_EQ(audio, std::string("one two"));
    EXPECT_EQ(FindHeader(transport->Requests()[0], "x-dashscope-sse"),
              std::string("enable"));
    EXPECT_EQ(json::parse(transport->Requests()[0].body)["input"]["format"],
              std::string("pcm"));

    EXPECT_EQ(run(audio).error.code, ErrorCode::RateLimited);
    EXPECT_EQ(run(audio).error.code, ErrorCode::ProviderError);   // no audio at all
}

void TestSpeechRefusals() {
    auto transport = std::make_shared<ScriptedTransport>();
    auto tts = CreateQwenCloudTextToSpeech(TestConfig(), nullptr, transport);
    auto expect = [&](const SpeakRequest& r, ErrorCode code) {
        EXPECT_EQ(tts->Speak(r).error.code, code);
    };
    SpeakRequest request;
    expect(request, ErrorCode::InvalidRequest);      // no text
    request.text = "hello";
    request.ssml = true;
    expect(request, ErrorCode::UnsupportedFormat);
    request.ssml   = false;
    request.format = TtsAudioFormat::Flac;
    expect(request, ErrorCode::UnsupportedFormat);
    request.format = TtsAudioFormat::Mp3;
    request.model  = "cosyvoice-v9";                 // no voice known for it
    expect(request, ErrorCode::InvalidRequest);
    EXPECT_EQ(tts->CloneVoice({}).error.code, ErrorCode::UnsupportedFormat);
    EXPECT_TRUE(transport->Requests().empty());
}

// ---------------------------------------------------------------------

void TestTranscription() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(JsonResponse(200, json{
        {"output", {{"text", "Guten Morgen"}}},
        {"usage", {{"input_tokens", 30}, {"output_tokens", 4}}}}));
    transport->ScriptResponse(JsonResponse(200, json{{"output", {{"text", ""}}}}));
    transport->ScriptResponse(JsonResponse(200, json{{"output", {{"other", 1}}}}));

    auto stt = CreateQwenCloudSpeechToText(TestConfig(), nullptr, transport);
    TranscribeRequest request;
    request.audio.bytes    = Bytes("WAV");
    request.audio.mimeType = "audio/x-wav";
    request.language       = "de-DE";
    request.options["vocabulary"] = std::string(R"({"UltraCanvas":4})");
    const TranscribeResponse resp = stt->Transcribe(request);
    EXPECT_TRUE(resp.error.IsOk());
    EXPECT_EQ(resp.text, std::string("Guten Morgen"));
    EXPECT_EQ(resp.usage.outputTokens, 4);

    EXPECT_EQ(transport->Requests()[0].url, kHost + kGeneration);
    json body = json::parse(transport->Requests()[0].body);
    EXPECT_EQ(body["model"], std::string("qwen-audio-3.1-asr-flash"));
    EXPECT_EQ(body["input"]["messages"][0]["content"], json::array({json{
        {"type", "input_audio"},
        {"input_audio", {{"data", Base64DataUrl("audio/wav",
                                                request.audio.bytes)}}}}}));
    EXPECT_EQ(body["parameters"], (json{
        {"format", "wav"}, {"language_hints", json::array({"de"})},
        {"vocabulary", {{"UltraCanvas", 4}}}}));

    // Silence is an answer; a reply without a text is not.
    EXPECT_TRUE(stt->Transcribe(request).error.IsOk());
    EXPECT_EQ(stt->Transcribe(request).error.code, ErrorCode::ProviderError);

    // By address: the format comes from the name in it.
    transport->ScriptResponse(JsonResponse(200, json{{"output", {{"text", "x"}}}}));
    TranscribeRequest remote;
    remote.audio.url = "https://example.com/Talk.MP3?sig=1";
    EXPECT_TRUE(stt->Transcribe(remote).error.IsOk());
    body = json::parse(transport->Requests()[3].body);
    EXPECT_EQ(body["input"]["messages"][0]["content"][0]["input_audio"]["data"],
              remote.audio.url);
    EXPECT_EQ(body["parameters"]["format"], std::string("mp3"));
}

void TestTranscriptionRefusals() {
    auto transport = std::make_shared<ScriptedTransport>();
    auto stt = CreateQwenCloudSpeechToText(TestConfig(), nullptr, transport);
    TranscribeRequest request;
    EXPECT_EQ(stt->Transcribe(request).error.code, ErrorCode::InvalidRequest);
    request.audio.bytes = Bytes("??");
    EXPECT_EQ(stt->Transcribe(request).error.code, ErrorCode::UnsupportedFormat);
    request.format.encoding = AudioEncoding::PcmS16Le;
    EXPECT_EQ(stt->Transcribe(request).error.code, ErrorCode::UnsupportedFormat);
    request.format.encoding    = AudioEncoding::Mp3;
    request.translateToEnglish = true;
    EXPECT_EQ(stt->Transcribe(request).error.code, ErrorCode::UnsupportedFormat);
    bool refused = false;
    EXPECT_TRUE(stt->StartLiveTranscribe({}, [&](const StreamingTranscriptEvent& ev) {
        refused = ev.kind == StreamingTranscriptKind::Error;
    }) == nullptr);
    EXPECT_TRUE(refused);
    EXPECT_TRUE(transport->Requests().empty());
}

// ---------------------------------------------------------------------

void TestFactoryRegistration() {
    auto has = [](const std::vector<std::string>& ids) {
        return std::find(ids.begin(), ids.end(), "qwen-cloud") != ids.end();
    };
    EXPECT_TRUE(has(ListTextLLMProviders()));
    EXPECT_TRUE(has(ListTranslatorProviders()));   // every chat provider is one
    EXPECT_TRUE(has(ListEmbeddingsProviders()));
    EXPECT_TRUE(has(ListImageGenProviders()));
    EXPECT_TRUE(has(ListTextToSpeechProviders()));
    EXPECT_TRUE(has(ListSpeechToTextProviders()));

    // It is a cloud provider: the default route does not choose it.
    for (const std::string& id :
         ResolveProviderOrder("textllm", {"mock", "qwen", "qwen-cloud"})) {
        EXPECT_TRUE(id != "qwen-cloud");
    }
#ifndef ULTRAAI_HAS_ULTRANET
    // Without a transport in the build it says so instead of failing later.
    Error error;
    EXPECT_TRUE(CreateTextLLM(TestConfig(), &error) == nullptr);
    EXPECT_EQ(error.code, ErrorCode::NetworkError);
#endif
}

} // namespace

int main() {
    TestChat();
    TestAddresses();
    TestMissingKey();
    TestChatErrors();
    TestChatStream();
    TestChatCapabilities();
    TestEmbeddingsInBatches();
    TestImageGeneration();
    TestImageEditing();
    TestImageErrors();
    TestSpeech();
    TestSpeechQwen3();
    TestSpeechStream();
    TestSpeechRefusals();
    TestTranscription();
    TestTranscriptionRefusals();
    TestFactoryRegistration();
    std::cout << "test_qwencloud_adapter: all checks passed" << std::endl;
    return 0;
}

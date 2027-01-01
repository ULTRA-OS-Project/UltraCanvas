// UltraAI/adapters/openai/src/OllamaChat.cpp
// Request, reply and stream of Ollama's /api/chat (OllamaChat.h).
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "OllamaChat.h"

#include "OpenAIInternal.h"
#include "UltraAIBase64.h"
#include "UltraAIHttpError.h"
#include "UltraAIMessageHistory.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <utility>
#include <vector>

namespace UltraAI {
namespace openai_detail {

namespace {

constexpr const char* kDraftOption  = "draft_num_predict";
constexpr size_t      kMaxErrorBody = 4096;

std::string Lowered(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) {
                       return static_cast<char>(std::tolower(c));
                   });
    return value;
}

std::optional<int64_t> IntOption(const OptionsMap& options, const char* key) {
    const auto it = options.find(key);
    if (it == options.end()) return std::nullopt;
    if (const auto* i = std::get_if<int64_t>(&it->second)) return *i;
    if (const auto* d = std::get_if<double>(&it->second)) {
        return static_cast<int64_t>(*d);
    }
    return std::nullopt;
}

const std::string& ModelOf(const ChatRequest& request,
                           const TextLLMConfig& config) {
    return !request.model.empty() ? request.model : config.defaultModel;
}

bool Fail(Error* outError, ErrorCode code, const std::string& message) {
    if (outError) {
        outError->code    = code;
        outError->message = message;
    }
    return false;
}

// Ollama takes a picture as bare base64.
bool AddImage(const ImagePart& image, json& images, Error* outError) {
    if (!image.bytes.empty()) {
        images.push_back(Base64Encode(image.bytes));
        return true;
    }
    const size_t comma = image.url.find(";base64,");
    if (image.url.rfind("data:", 0) == 0 && comma != std::string::npos) {
        images.push_back(image.url.substr(comma + 8));
        return true;
    }
    return Fail(outError, ErrorCode::InvalidRequest,
                "Ollama takes the picture itself (ImagePart::bytes), "
                "not its address");
}

bool AddMessage(const Message& m, std::map<std::string, std::string>& toolNames,
                json& messages, Error* outError) {
    json msg;
    std::string text = m.text;
    switch (m.role) {
        case Role::System:
            msg["role"] = "system";
            break;
        case Role::Tool: {
            msg["role"] = "tool";
            msg["tool_call_id"] = m.toolCallId;
            // The result is matched to its tool by name.
            const auto it = toolNames.find(m.toolCallId);
            const std::string& name = it != toolNames.end() ? it->second : m.name;
            if (!name.empty()) msg["tool_name"] = name;
            break;
        }
        case Role::User:
        case Role::Assistant: {
            msg["role"] = m.role == Role::User ? "user" : "assistant";
            json images = json::array();
            for (const auto& part : m.parts) {
                std::string more;
                if (const auto* t = std::get_if<TextPart>(&part)) {
                    more = t->text;
                } else if (const auto* image = std::get_if<ImagePart>(&part)) {
                    if (!AddImage(*image, images, outError)) return false;
                } else {
                    const auto& file = std::get<FilePart>(part);
                    if (!file.bytes.empty()) {
                        return Fail(outError, ErrorCode::UnsupportedFormat,
                                    "Ollama takes no files, only text and "
                                    "pictures");
                    }
                    more = file.url;
                }
                if (more.empty()) continue;
                if (!text.empty()) text += "\n";
                text += more;
            }
            if (!images.empty()) msg["images"] = std::move(images);
            if (m.role == Role::Assistant && !m.toolCalls.empty()) {
                json calls = json::array();
                for (const auto& call : m.toolCalls) {
                    toolNames[call.id] = call.name;
                    json arguments = ParseJsonLenient(call.argumentsJson);
                    if (!arguments.is_object()) arguments = json::object();
                    calls.push_back(json{
                        {"id", call.id},
                        {"function", {{"name", call.name},
                                      {"arguments", std::move(arguments)}}}});
                }
                msg["tool_calls"] = std::move(calls);
            }
            break;
        }
    }
    msg["content"] = std::move(text);
    messages.push_back(std::move(msg));
    return true;
}

// OpenAI's names for how much to think, as /v1/chat/completions reads them.
json ThinkFromEffort(const std::string& effort) {
    if (effort == "none")                       return false;
    if (effort == "minimal")                    return "low";
    if (effort == "xhigh" || effort == "ultra") return "max";
    return effort;
}

// The caller's options: what /api/chat has as a field of its own goes there,
// the rest are the model's parameters.
void PlaceOptions(json& body, const OptionsMap& options) {
    json fields = json::object();
    ApplyOptions(fields, options);
    for (auto& [key, value] : fields.items()) {
        if (key == "think" || key == "keep_alive" || key == "format" ||
            key == "truncate" || key == "shift" || key == "logprobs" ||
            key == "top_logprobs") {
            body[key] = value;
        } else if (key == "reasoning_effort" && value.is_string()) {
            body["think"] = ThinkFromEffort(value.get<std::string>());
        } else if (key == "reasoning" && value.is_object()) {
            const auto effort = value.find("effort");
            if (effort != value.end() && effort->is_string()) {
                body["think"] = ThinkFromEffort(effort->get<std::string>());
            }
        } else if (key == "max_tokens" || key == "max_completion_tokens") {
            body["options"]["num_predict"] = value;
        } else if (key == "options" && value.is_object()) {
            body["options"].update(value);
        } else {
            body["options"][key] = value;
        }
    }
}

std::string StringAt(const json& j, const char* key) {
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>()
                                            : std::string();
}

std::vector<ToolCall> ToolCallsOf(const json& message, int& count) {
    std::vector<ToolCall> out;
    const auto calls = message.find("tool_calls");
    if (calls == message.end() || !calls->is_array()) return out;
    for (const auto& entry : *calls) {
        if (!entry.is_object()) continue;
        const auto fn = entry.find("function");
        if (fn == entry.end() || !fn->is_object()) continue;
        ToolCall call;
        ++count;
        call.id = StringAt(entry, "id");
        // Older versions send none; the result has to name its call.
        if (call.id.empty()) call.id = "call_" + std::to_string(count);
        call.name = StringAt(*fn, "name");
        const auto arguments = fn->find("arguments");
        call.argumentsJson = arguments != fn->end() && arguments->is_object()
                                 ? Dump(*arguments) : "{}";
        out.push_back(std::move(call));
    }
    return out;
}

void ReadUsage(const json& j, TokenUsage& usage) {
    const auto read = [&j](const char* key, int32_t& value) {
        const auto it = j.find(key);
        if (it != j.end() && it->is_number()) value = it->get<int32_t>();
    };
    read("prompt_eval_count", usage.inputTokens);
    read("eval_count", usage.outputTokens);
    read("prompt_eval_cached_count", usage.cachedInputTokens);
}

FinishReason FinishOf(const json& j, bool calledTools) {
    if (calledTools) return FinishReason::ToolCalls;
    const std::string reason = StringAt(j, "done_reason");
    if (reason == "length") return FinishReason::Length;
    // Older versions finish without giving a reason.
    if (reason == "stop" || reason.empty()) return FinishReason::Stop;
    return FinishReason::Unknown;
}

} // namespace

std::optional<int64_t> DraftNumPredictFor(const ChatRequest& request,
                                          const TextLLMConfig& config) {
    for (const OptionsMap* options : {&request.options, &config.providerOptions}) {
        if (const auto value = IntOption(*options, kDraftOption)) return value;
    }
    if (Lowered(ModelOf(request, config)).find("qwen4") != std::string::npos) {
        return 0;
    }
    return std::nullopt;
}

bool IsOllamaVersion(int statusCode, const std::string& body) {
    if (statusCode != 200) return false;
    const json j = ParseJsonLenient(body);
    return j.is_object() && !StringAt(j, "version").empty();
}

json BuildOllamaRequest(const ChatRequest& request, const TextLLMConfig& config,
                        int64_t draftNumPredict, bool stream, Error* outError) {
    const std::string& model = ModelOf(request, config);
    if (model.empty()) {
        Fail(outError, ErrorCode::InvalidRequest,
             "no model specified: set ChatRequest::model or "
             "ProviderConfig::defaultModel");
        return json();
    }

    json body;
    body["model"]   = model;
    body["stream"]  = stream;
    body["options"] = json::object();

    json messages = json::array();
    std::map<std::string, std::string> toolNames;   // call id -> tool
    for (const auto& m : MergeSameRoleTurns(request.messages)) {
        if (!AddMessage(m, toolNames, messages, outError)) return json();
    }
    body["messages"] = std::move(messages);

    json& options = body["options"];
    const auto& s = request.sampling;
    if (s.temperature)      options["temperature"] = *s.temperature;
    if (s.topP)             options["top_p"]       = *s.topP;
    if (s.maxOutputTokens)  options["num_predict"] = *s.maxOutputTokens;
    if (s.seed)             options["seed"]        = *s.seed;
    if (s.presencePenalty)  options["presence_penalty"]  = *s.presencePenalty;
    if (s.frequencyPenalty) options["frequency_penalty"] = *s.frequencyPenalty;
    if (!s.stopSequences.empty()) options["stop"] = s.stopSequences;

    // Ollama has no field for how a tool is chosen: "none" is said by
    // offering none.
    if (!request.tools.empty() && request.toolChoice != ToolChoice::NoTool) {
        json tools = json::array();
        for (const auto& t : request.tools) {
            json schema = ParseJsonLenient(t.parametersJsonSchema);
            if (schema.is_discarded()) schema = json{{"type", "object"}};
            tools.push_back(json{
                {"type", "function"},
                {"function", {{"name", t.name},
                              {"description", t.description},
                              {"parameters", std::move(schema)}}}});
        }
        body["tools"] = std::move(tools);
    }

    if (request.responseFormat == ResponseFormat::JsonObject) {
        body["format"] = "json";
    } else if (request.responseFormat == ResponseFormat::JsonSchema) {
        json schema = ParseJsonLenient(request.jsonSchema);
        if (schema.is_discarded()) schema = json{{"type", "object"}};
        body["format"] = std::move(schema);
    }

    PlaceOptions(body, config.providerOptions);
    PlaceOptions(body, request.options);
    body["options"][kDraftOption] = draftNumPredict;
    return body;
}

ChatResponse ParseOllamaResponse(const std::string& body) {
    ChatResponse out;
    const json j = ParseJsonLenient(body);
    const auto message = j.is_object() ? j.find("message") : j.end();
    if (!j.is_object() || message == j.end() || !message->is_object()) {
        out.error = MapOllamaError(0, body);
        return out;
    }
    int count = 0;
    out.model        = StringAt(j, "model");
    out.text         = StringAt(*message, "content");
    out.toolCalls    = ToolCallsOf(*message, count);
    out.finishReason = FinishOf(j, count > 0);
    ReadUsage(j, out.usage);
    return out;
}

Error MapOllamaError(int statusCode, const std::string& body) {
    const json j = ParseJsonLenient(body);
    const std::string message = j.is_object() ? StringAt(j, "error") : "";
    if (statusCode >= 400) {
        return MapHttpStatus(statusCode, message.empty() ? body.substr(0, 200)
                                                         : message);
    }
    Error error;
    error.code    = ErrorCode::ProviderError;
    error.message = message.empty() ? "Ollama's reply has no message" : message;
    return error;
}

void OllamaStream::Feed(const std::string& chunk, const StreamCallback& onEvent) {
    if (head_.size() < kMaxErrorBody) {
        head_ += chunk.substr(0, kMaxErrorBody - head_.size());
    }
    pending_ += chunk;
    size_t start = 0;
    for (size_t end; (end = pending_.find('\n', start)) != std::string::npos;
         start = end + 1) {
        Line(pending_.substr(start, end - start), onEvent);
    }
    pending_.erase(0, start);
}

void OllamaStream::Line(const std::string& line, const StreamCallback& onEvent) {
    const json j = ParseJsonLenient(line);
    if (!j.is_object()) return;
    if (j.contains("error")) {
        error_ = MapOllamaError(0, line);
        return;
    }

    const auto message = j.find("message");
    if (message != j.end() && message->is_object()) {
        StreamEvent text;
        text.kind      = StreamEventKind::TextDelta;
        text.textDelta = StringAt(*message, "content");
        if (!text.textDelta.empty()) onEvent(text);
        // A call arrives whole.
        for (const ToolCall& call : ToolCallsOf(*message, calls_)) {
            StreamEvent event;
            event.kind          = StreamEventKind::ToolCallDelta;
            event.toolCallDelta = call;
            onEvent(event);
            event.kind = StreamEventKind::ToolCallEnd;
            onEvent(event);
        }
    }

    const auto done = j.find("done");
    if (done != j.end() && done->is_boolean() && done->get<bool>()) {
        done_   = true;
        finish_ = FinishOf(j, calls_ > 0);
        ReadUsage(j, usage_);
        StreamEvent event;
        event.kind  = StreamEventKind::UsageUpdate;
        event.usage = usage_;
        onEvent(event);
    }
}

StreamEvent OllamaStream::Finish(const Error& transportError, int statusCode,
                                 const StreamCallback& onEvent) {
    StreamEvent event;
    event.kind = StreamEventKind::Error;
    if (statusCode >= 400) {
        // The error's text came as the body; it says more than the status.
        event.error = MapOllamaError(statusCode, head_);
        return event;
    }
    if (!transportError.IsOk()) {
        event.error = transportError;
        return event;
    }
    if (!pending_.empty()) {
        Line(pending_, onEvent);
        pending_.clear();
    }
    if (!error_.IsOk()) {
        event.error = error_;
    } else if (!done_) {
        event.error.code    = ErrorCode::ProviderError;
        event.error.message = "Ollama ended the stream before the answer was "
                              "complete";
    } else {
        event.kind         = StreamEventKind::Done;
        event.finishReason = finish_;
        event.usage        = usage_;
    }
    return event;
}

} // namespace openai_detail
} // namespace UltraAI

// UltraAI/adapters/openai/src/OllamaChat.h
// Ollama's own chat endpoint (POST {baseUrl}/api/chat), for the requests its
// OpenAI-compatible one cannot carry. /v1/chat/completions drops every model
// parameter it has no field for without a word, "draft_num_predict" among
// them, and what one request sets is gone with the next one that leaves it
// out - so a request that needs the parameter goes here, every time.
//
// draft_num_predict is how many tokens the server guesses ahead with the
// model's drafting layers. They take memory of their own: a model that fits
// the graphics card without them can lose layers to the processor with them.
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module
#pragma once

#include "UltraAITextLLM.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace UltraAI {
namespace openai_detail {

// The draft_num_predict a request to Ollama goes out with: the caller's own
// ("draft_num_predict" in ChatRequest::options, else in providerOptions),
// else 0 - no drafting - for Qwen4. None: the model's own setting stands and
// the request takes the OpenAI-compatible way.
std::optional<int64_t> DraftNumPredictFor(const ChatRequest& request,
                                          const TextLLMConfig& config);

// Whether a reply to GET {baseUrl}/api/version is Ollama's.
bool IsOllamaVersion(int statusCode, const std::string& body);

// The /api/chat body. Null with *outError filled when the request cannot be
// put that way (no model, a picture given by its address).
nlohmann::json BuildOllamaRequest(const ChatRequest& request,
                                  const TextLLMConfig& config,
                                  int64_t draftNumPredict, bool stream,
                                  Error* outError);

// The whole reply of a request with "stream": false.
ChatResponse ParseOllamaResponse(const std::string& body);

// {"error":"model 'x' not found"} behind an HTTP status.
Error MapOllamaError(int statusCode, const std::string& body);

// Assembles a streamed reply: one JSON object per line, cut into chunks at
// arbitrary places.
class OllamaStream {
public:
    void Feed(const std::string& chunk, const StreamCallback& onEvent);
    // The terminal event (Done or Error) of the stream.
    StreamEvent Finish(const Error& transportError, int statusCode,
                       const StreamCallback& onEvent);

private:
    void Line(const std::string& line, const StreamCallback& onEvent);

    std::string pending_;
    std::string head_;          // the start of the body: an error's JSON
    int calls_ = 0;
    bool done_ = false;
    FinishReason finish_ = FinishReason::Unknown;
    TokenUsage usage_;
    Error error_;
};

} // namespace openai_detail
} // namespace UltraAI

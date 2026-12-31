// UltraAI/adapters/qwencloud/src/QwenCloudInternal.h
// Helpers shared by the hosted Qwen adapters: the service's address, the
// credential, option pass-through, the error envelope of the native surface
// (which can arrive inside an HTTP 200), the JSON exchange and the download
// of a finished picture or recording.
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module
#pragma once

#include "UltraAIBase64.h"
#include "UltraAICommon.h"
#include "UltraAICredentials.h"
#include "UltraAIHttpError.h"
#include "UltraAITransport.h"
#ifdef ULTRAAI_HAS_ULTRANET
#include "UltraAIUltraNetTransport.h"
#endif

#include <nlohmann/json.hpp>

#include <cctype>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

namespace UltraAI {
namespace qwencloud_detail {

using nlohmann::json;

constexpr const char* kProviderId     = "qwen-cloud";
constexpr const char* kVaultRef       = "ai.qwen-cloud.api_key";
constexpr const char* kDefaultHost    = "https://dashscope-intl.aliyuncs.com";
constexpr const char* kGenerationPath =
    "/api/v1/services/aigc/multimodal-generation/generation";
constexpr const char* kSynthesizerPath =
    "/api/v1/services/audio/tts/SpeechSynthesizer";

constexpr const char* kDefaultChatModel      = "qwen3.8-flash";
constexpr const char* kDefaultEmbeddingModel = "text-embedding-v4";
constexpr const char* kDefaultImageModel     = "qwen-image-3.0";
constexpr const char* kDefaultSpeechModel    = "qwen-audio-3.1-tts-flash";
constexpr const char* kDefaultHearingModel   = "qwen-audio-3.1-asr-flash";

// The request's text. A stray byte that is not UTF-8 (a prompt read from an
// old file) goes out as U+FFFD; the library would throw on it.
inline std::string Dump(const json& body) {
    return body.dump(-1, ' ', false, json::error_handler_t::replace);
}

inline json ParseJsonLenient(const std::string& text) {
    return json::parse(text, nullptr, /*allow_exceptions=*/false);
}

// A string member, or "" when it is absent, null or something else.
inline std::string Str(const json& object, const char* key) {
    if (!object.is_object()) return {};
    auto it = object.find(key);
    return it != object.end() && it->is_string() ? it->get<std::string>()
                                                 : std::string();
}

// A number member, or 0.
inline double Num(const json& object, const char* key) {
    if (!object.is_object()) return 0.0;
    auto it = object.find(key);
    return it != object.end() && it->is_number() ? it->get<double>() : 0.0;
}

inline bool StartsWith(const std::string& text, const std::string& prefix) {
    return text.rfind(prefix, 0) == 0;
}

inline bool EndsWith(const std::string& text, const std::string& suffix) {
    return text.size() >= suffix.size() &&
           text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

inline std::string Lower(std::string text) {
    for (char& c : text) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return text;
}

// The host both surfaces hang under. The service's documentation prints the
// address of one surface ("https://.../compatible-mode/v1"), so whatever part
// of it was copied along comes off again.
inline std::string ServiceHost(const std::string& configured) {
    std::string host = configured.empty() ? kDefaultHost : configured;
    auto trimSlashes = [&host] {
        while (!host.empty() && host.back() == '/') host.pop_back();
    };
    trimSlashes();
    for (const char* suffix : {"/compatible-mode/v1", "/compatible-mode",
                               "/api/v1", "/v1"}) {
        if (EndsWith(host, suffix)) {
            host.resize(host.size() - std::string(suffix).size());
            trimSlashes();
            break;
        }
    }
    return host;
}

// BCP-47 "de-CH" -> "de".
inline std::string PrimaryLanguage(const std::string& tag) {
    return Lower(tag.substr(0, tag.find_first_of("-_")));
}

// Apply an OptionsMap to a request object. String values that parse as JSON
// objects or arrays are embedded structurally.
inline void ApplyOptions(json& target, const OptionsMap& options) {
    for (const auto& [key, value] : options) {
        if (const auto* b = std::get_if<bool>(&value))          target[key] = *b;
        else if (const auto* i = std::get_if<int64_t>(&value))  target[key] = *i;
        else if (const auto* d = std::get_if<double>(&value))   target[key] = *d;
        else if (const auto* s = std::get_if<std::string>(&value)) {
            json parsed = ParseJsonLenient(*s);
            if (!parsed.is_discarded() &&
                (parsed.is_object() || parsed.is_array())) {
                target[key] = std::move(parsed);
            } else {
                target[key] = *s;
            }
        }
    }
}

// The service's error codes. The two surfaces spell the same code differently
// ("InvalidApiKey" and "invalid_api_key", "Throttling.RateQuota"), so the
// comparison ignores case and punctuation. Returns false for a code that says
// no more than the HTTP status does.
inline bool MapServiceCode(const std::string& code, ErrorCode& out) {
    std::string plain;
    for (unsigned char c : code) {
        if (std::isalnum(c)) plain += static_cast<char>(std::tolower(c));
    }
    auto has = [&plain](const char* part) {
        return plain.find(part) != std::string::npos;
    };
    if (has("datainspection"))                     out = ErrorCode::ContentFiltered;
    else if (has("arrearage") || has("freetier"))  out = ErrorCode::QuotaExceeded;
    else if (has("throttling") || has("limitrequests") ||
             has("ratelimit"))                     out = ErrorCode::RateLimited;
    else if (has("modelnotexist") || has("modelnotfound"))
                                                   out = ErrorCode::ModelNotFound;
    else if (has("invalidapikey") || has("accessdenied"))
                                                   out = ErrorCode::AuthenticationFailed;
    else if (has("invalidparameter"))              out = ErrorCode::InvalidRequest;
    else if (has("timeout"))                       out = ErrorCode::Timeout;
    else if (has("internalerror") || has("serviceunavailable"))
                                                   out = ErrorCode::ProviderError;
    else return false;
    return true;
}

// Sharpen an error that carries the service's own code in providerCode.
inline void RefineError(Error& error) {
    if (error.IsOk()) return;
    ErrorCode code;
    if (MapServiceCode(error.providerCode, code)) error.code = code;
}

// The native surface's envelope: {"code":"...","message":"...",
// "request_id":"..."}, with an HTTP error or inside a 200. True when `body`
// is one; *outError is filled.
inline bool IsFailure(const json& body, int statusCode, Error* outError) {
    const std::string code = Str(body, "code");
    const bool answered = body.is_object() && body.contains("output") &&
                          body["output"].is_object() && !body["output"].empty();
    if (code.empty() || (answered && statusCode < 400)) return false;
    if (outError) {
        const std::string message = Str(body, "message");
        *outError = MapHttpStatus(statusCode >= 400 ? statusCode : 500, message);
        outError->message      = message.empty() ? code : message;
        outError->providerCode = code;
        RefineError(*outError);
    }
    return true;
}

// POST a JSON body and read the JSON answer; every way it can fail ends in
// *outError.
inline bool PostJson(ITransport& transport, const std::string& url,
                     const std::string& key, int timeoutMs, const json& body,
                     json& out, Error* outError) {
    TransportRequest net;
    net.method    = "POST";
    net.url       = url;
    net.timeoutMs = timeoutMs;
    net.headers   = {{"content-type", "application/json"},
                     {"authorization", "Bearer " + key}};
    net.body      = Dump(body);

    Error transportError;
    const TransportResponse resp = transport.Request(net, &transportError);
    if (!transportError.IsOk()) {
        if (outError) *outError = transportError;
        return false;
    }
    out = ParseJsonLenient(resp.body);
    if (IsFailure(out, resp.statusCode, outError)) return false;
    if (resp.statusCode >= 400) {
        if (outError) *outError = MapHttpStatus(resp.statusCode, resp.body.substr(0, 200));
        return false;
    }
    if (!out.is_object()) {
        if (outError) {
            outError->code    = ErrorCode::ProviderError;
            outError->message = "the Qwen service's answer is not a JSON object";
        }
        return false;
    }
    return true;
}

// Fetch a result the service put into its storage. The address is signed and
// belongs to another host, so the key never goes along; the service hands
// some of them out as http://, which its storage also answers on https.
inline bool Download(ITransport& transport, std::string url, int timeoutMs,
                     TransportResponse& out, Error* outError) {
    if (StartsWith(url, "http://")) {
        const std::string host = url.substr(7, url.find('/', 7) - 7);
        if (EndsWith(host, ".aliyuncs.com")) url = "https://" + url.substr(7);
    }
    TransportRequest net;
    net.method    = "GET";
    net.url       = url;
    net.timeoutMs = timeoutMs;

    Error transportError;
    out = transport.Request(net, &transportError);
    if (!transportError.IsOk()) {
        if (outError) *outError = transportError;
        return false;
    }
    if (out.statusCode >= 400) {
        if (outError) {
            *outError = MapHttpStatus(out.statusCode, "downloading the result failed");
            // A storage refusal says nothing about the account's key or model.
            outError->code = ErrorCode::ProviderError;
        }
        return false;
    }
    return true;
}

// A picture or recording as the API takes it: its address, or its bytes in a
// data URL.
inline std::string MediaReference(const MediaBlob& blob,
                                  const std::string& fallbackMime) {
    if (blob.bytes.empty()) return blob.url;
    return Base64DataUrl(blob.mimeType.empty() ? fallbackMime : blob.mimeType,
                         blob.bytes);
}

// The key, resolved once and kept; a failed lookup is tried again next time.
class KeyHolder {
public:
    bool Resolve(const ProviderConfig& config, std::string& outKey,
                 Error* outError) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (key_.empty()) {
            Error error;
            key_ = ResolveApiKey(config, &error);
            if (key_.empty()) {
                if (outError) *outError = error;
                return false;
            }
        }
        outKey = key_;
        return true;
    }

private:
    std::mutex mutex_;
    std::string key_;
};

// Built by the default route a config names no credential: it is then the
// canonical vault entry.
inline ProviderConfig WithCredential(ProviderConfig config) {
    if (config.apiKey.empty() && config.apiKeyVaultRef.empty()) {
        config.apiKeyVaultRef = kVaultRef;
    }
    return config;
}

inline bool EnsureTransport(std::shared_ptr<ITransport>& transport,
                            Error* outError) {
    if (transport) return true;
#ifdef ULTRAAI_HAS_ULTRANET
    transport = std::make_shared<UltraNetTransport>();
    return true;
#else
    if (outError) {
        outError->code    = ErrorCode::NetworkError;
        outError->message = "the hosted Qwen adapter needs a transport: build "
                            "with ULTRAAI_USE_ULTRANET=ON or inject one";
    }
    return false;
#endif
}

} // namespace qwencloud_detail
} // namespace UltraAI

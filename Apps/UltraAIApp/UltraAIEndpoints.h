// Apps/UltraAIApp/UltraAIEndpoints.h
// A reusable "endpoint" is one configured model/provider — a name, a
// provider id, an optional base URL and default model — together with the
// set of AI capabilities ("modes") it is allowed to serve. One endpoint can
// back several modes (e.g. an OpenAI key serving Chat, Vision and TTS), so
// the dashboard's Settings dialog configures endpoints once instead of
// repeating provider/model/key rows in every per-mode dialog.
//
// Endpoints persist to a JSON file under the platform config directory
// (UltraAIApp/endpoints.json). API keys are NOT stored here — they live in
// UltraVault under the per-endpoint ref ai.endpoint.<id>.api_key.
// Version: 0.2.0 - draftTokens: how far an Ollama server drafts ahead
// Version: 0.1.1 - CapabilityTitle: a capability's label, translated
// Version: 0.1.0
// Author: UltraAI Module
#pragma once

#include "UltraAITextLLM.h"   // UltraAI::TextLLMConfig (= ProviderConfig)

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace UltraAIApp {

// The ten UltraAI capabilities, in dashboard display order.
enum class AICapability {
    Chat,
    Embeddings,
    SpeechToText,
    TextToSpeech,
    Translation,
    ImageGen,
    Vision,
    VideoGen,
    MusicGen,
    CodeAssist
};

// One entry per capability: the enum, its stable serialization id, and a
// human label for checkboxes/menus.
struct CapabilityInfo {
    AICapability cap;
    const char*  id;     // stable, stored in JSON (e.g. "chat")
    const char*  label;  // its name in English (e.g. "Chat (LLM)"); show CapabilityTitle
};

// A capability's name as the user reads it: `label`, translated (Tr). On the
// UI thread.
std::string CapabilityTitle(AICapability cap);

// All capabilities in display order.
const std::vector<CapabilityInfo>& AllCapabilities();

// Serialization id for a capability (stable across releases).
const char* CapabilityId(AICapability cap);
// Parse a serialization id back to a capability; false when unrecognised.
bool ParseCapability(const std::string& id, AICapability& out);

// A single configured endpoint.
struct Endpoint {
    // A model the endpoint's server advertises, discovered via /v1/model/info.
    struct DiscoveredModel {
        std::string name;   // model_name — the string used as the request "model"
        std::string task;   // model_info.task ("translation", ...); may be empty
        std::string mode;   // model_info.mode ("chat", ...); may be empty
        // BCP-47 code -> English name; only for models that advertise it
        // (translation models). Kept as a vector to preserve server order.
        std::vector<std::pair<std::string, std::string>> supportedLanguages;
    };

    std::string id;            // stable slug; also keys the vault ref
    std::string name;          // friendly display name
    std::string providerId;    // "openai" | "anthropic" | "llama-cpp" | "mock" | ...
    std::string baseUrl;       // optional self-hosted override
    std::string defaultModel;  // model id / GGUF path / checkpoint
    std::set<AICapability> modes;
    // How many tokens an Ollama server drafts ahead with the model's drafting
    // layers (its draft_num_predict; 0: none). Empty: UltraAI decides - none
    // for Qwen4, the model's own setting for any other. Other servers do not
    // take it.
    std::optional<int64_t> draftTokens;
    // Models discovered from the server (/v1/model/info); may be empty. Cached
    // in endpoints.json so dialogs can offer them (and their translation
    // languages) without re-fetching.
    std::vector<DiscoveredModel> models;

    bool Supports(AICapability c) const { return modes.count(c) != 0; }

    // UltraVault reference where this endpoint's API key is stored. Keyed by
    // the endpoint id (not the provider) so two endpoints sharing a provider
    // keep distinct keys.
    std::string VaultRef() const { return "ai.endpoint." + id + ".api_key"; }
};

// Reads what is typed for Endpoint::draftTokens: nothing leaves it empty, else
// a whole number from 0 to kMaxDraftTokens. False when it is neither.
inline constexpr int64_t kMaxDraftTokens = 64;
bool ParseDraftTokens(const std::string& text, std::optional<int64_t>& out);
// The field's text for a value: "" when it is empty.
std::string DraftTokensText(const std::optional<int64_t>& value);

// Process-wide store, backed by endpoints.json.
class EndpointStore {
public:
    static EndpointStore& Instance();

    // Read/write the JSON file. Load() on a missing file succeeds with an
    // empty set. Both return false only on a real parse/IO error.
    bool Load();
    bool Save() const;

    const std::vector<Endpoint>& All() const { return endpoints_; }
    // Endpoints whose modes include `c`, in stored order.
    std::vector<Endpoint> ForCapability(AICapability c) const;
    const Endpoint* FindById(const std::string& id) const;

    // Insert (by id) or replace an existing endpoint.
    void Upsert(const Endpoint& e);
    void Remove(const std::string& id);

    // A unique slug derived from a friendly name (falls back to "endpoint").
    std::string MakeId(const std::string& name) const;

    static std::string ConfigDir();   // platform config dir + "/UltraAI"
    static std::string ConfigPath();  // ConfigDir() + "/endpoints.json"

private:
    EndpointStore() = default;
    std::vector<Endpoint> endpoints_;
};

// Build a TextLLMConfig (a ProviderConfig) from an endpoint. Sets the
// provider id, base URL, default model and the vault ref for the key; the
// network adapter resolves the key from UltraVault at call time. A colibri
// endpoint also carries providerOptions["autostart"] when the user allowed
// it (UltraAIAppSettings::colibriAutostart), and one that can be an Ollama
// server ("openai", "qwen") its draftTokens, when set, as
// providerOptions["draft_num_predict"].
UltraAI::TextLLMConfig ToTextLLMConfig(const Endpoint& e);

// Result of a /v1/model/info query against an endpoint's server.
struct ModelInfoFetch {
    bool ok = false;
    std::string error;                          // human-readable failure reason
    std::vector<Endpoint::DiscoveredModel> models;
};

// Blocking GET {baseUrl}/v1/model/info with the key as a Bearer token; parses
// LiteLLM's {"data":[{model_name, model_info:{task,mode,supported_languages}}]}.
// baseUrl must be non-empty (the path is proxy-specific). Safe to call off the
// UI thread. Never throws; failures come back as ok=false with a readable error.
ModelInfoFetch FetchModelInfo(const std::string& baseUrl,
                              const std::string& apiKey, int timeoutMs = 15000);

} // namespace UltraAIApp

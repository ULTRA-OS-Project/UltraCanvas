// UltraAI/adapters/colibri/src/ColibriTextLLM.cpp
// The `colibri` ITextLLM: the OpenAI adapter speaks the wire protocol; this
// finds colibri's server, makes sure it is colibri, fills in the one model
// it serves, waits while it loads (and starts it, when asked to), and
// looks for it again after a call that failed, since the user may stop it,
// start it, or switch it to another model at any time.
// Version: 0.1.1 - ProbeColibriServerFor: the server a config points at, found as the provider finds it
// Version: 0.1.0
// Last Modified: 2026-12-13
// Author: UltraAI Module

#include "UltraAIColibri.h"
#include "ColibriInternal.h"

#include "UltraAICredentials.h"
#include "UltraAIOpenAI.h"
#include "UltraAIStreamHandleBase.h"
#ifdef ULTRAAI_HAS_ULTRANET
#include "UltraAIUltraNetTransport.h"
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace UltraAI {

namespace {

// A probe must not stall a caller behind the long chat timeout.
constexpr int kProbeTimeoutMs = 2000;
// While the model loads, /health is asked about once a second (a probe of
// a loading server itself takes kProbeTimeoutMs).
constexpr int kPollIntervalMs = 1000;
// The default wait for a model to load: the largest take minutes.
constexpr int64_t kDefaultStartTimeoutMs = 15LL * 60 * 1000;
// After colibri's launcher has started the server, how long the port may
// stay closed before the start counts as failed (Python's start-up).
constexpr int64_t kPortGraceMs = 60LL * 1000;
// A model streaming its experts from the disk can take minutes to answer.
constexpr int32_t kChatTimeoutMs = 30 * 60 * 1000;

// providerOptions keys this adapter reads itself (not passed on).
constexpr const char* kOptSetupHome    = "setup_home";
constexpr const char* kOptAutostart    = "autostart";
constexpr const char* kOptStartTimeout = "start_timeout_ms";

std::string OptionString(const OptionsMap& options, const char* key) {
    auto it = options.find(key);
    if (it == options.end()) return {};
    if (const auto* s = std::get_if<std::string>(&it->second)) return *s;
    return {};
}

bool OptionBool(const OptionsMap& options, const char* key, bool fallback) {
    auto it = options.find(key);
    if (it == options.end()) return fallback;
    if (const auto* b = std::get_if<bool>(&it->second)) return *b;
    if (const auto* i = std::get_if<int64_t>(&it->second)) return *i != 0;
    if (const auto* s = std::get_if<std::string>(&it->second)) {
        return *s == "1" || *s == "true" || *s == "yes" || *s == "on";
    }
    return fallback;
}

int64_t OptionInt(const OptionsMap& options, const char* key, int64_t fallback) {
    auto it = options.find(key);
    if (it == options.end()) return fallback;
    if (const auto* i = std::get_if<int64_t>(&it->second)) return *i;
    if (const auto* d = std::get_if<double>(&it->second)) return static_cast<int64_t>(*d);
    return fallback;
}

Error MakeError(ErrorCode code, std::string message, std::string providerCode) {
    Error error;
    error.code         = code;
    error.message      = std::move(message);
    error.providerCode = std::move(providerCode);
    return error;
}

// Where a provider made from `config` looks for colibri: the configured
// address (whatever answers there), else the one in colibri's setup, else
// the default; and the key, when one is configured.
struct Target {
    bool configured = false;      // baseUrl was given
    ColibriSetup setup;
    bool haveSetup = false;
    std::string setupError;
    std::string baseUrl;
    std::string key;
};

Target FindTarget(const TextLLMConfig& config) {
    Target target;
    target.configured = !config.baseUrl.empty();
    target.haveSetup  = ReadColibriSetup(target.setup, &target.setupError,
                                         OptionString(config.providerOptions, kOptSetupHome));
    target.baseUrl = target.configured ? colibri_detail::NormalizeBaseUrl(config.baseUrl)
                                       : (target.haveSetup ? target.setup.baseUrl : std::string());
    if (target.baseUrl.empty()) target.baseUrl = kColibriDefaultBaseUrl;
    if (!config.apiKey.empty() || !config.apiKeyVaultRef.empty()) {
        Error ignored;
        target.key = ResolveApiKey(config, &ignored);
    }
    return target;
}

// An error after which the server is looked for again: it stopped, it was
// switched to another model, or it is being restarted.
bool CallsForAnotherLook(const Error& error) {
    return error.code == ErrorCode::NetworkError || error.code == ErrorCode::ModelNotFound ||
           error.code == ErrorCode::Timeout;
}

class ColibriTextLLM : public ITextLLM {
public:
    ColibriTextLLM(TextLLMConfig config, std::shared_ptr<ITransport> transport)
        : config_(std::move(config)), transport_(std::move(transport)) {}

    ProviderCapabilities GetCapabilities() const override {
        ProviderCapabilities caps;
        caps.providerId        = "colibri";
        caps.supportsStreaming = true;
        caps.supportsTools     = true;

        Error ignored;
        // A capability query neither starts colibri nor waits for it.
        if (!Resolve(/*mayStartOrWait=*/false, &ignored)) return caps;

        std::lock_guard<std::mutex> lock(mutex_);
        caps.supportsTools  = status_.supportsTools;
        caps.supportsVision = status_.acceptsImages;
        ModelInfo model;
        model.id                = model_;
        model.displayName       = modelName_.empty() ? model_ : modelName_ + " (" + model_ + ")";
        model.contextWindow     = status_.contextTokens > 0 && status_.contextTokens < INT32_MAX
                                      ? static_cast<int32_t>(status_.contextTokens) : 0;
        model.maxOutputTokens   = status_.maxTokens > 0 && status_.maxTokens < INT32_MAX
                                      ? static_cast<int32_t>(status_.maxTokens) : 0;
        model.supportsVision    = status_.acceptsImages;
        model.supportsTools     = status_.supportsTools;
        model.supportsStreaming = true;
        model.runsLocally       = true;
        caps.models.push_back(std::move(model));
        return caps;
    }

    ChatResponse Chat(const ChatRequest& request) override {
        ChatResponse out;
        ChatRequest resolved = request;
        ITextLLM* inner = Prepare(resolved, &out.error);
        if (!inner) return out;
        out = inner->Chat(resolved);
        if (CallsForAnotherLook(out.error)) staleShared_->store(true);
        return out;
    }

    std::future<ChatResponse> ChatAsync(const ChatRequest& request) override {
        return std::async(std::launch::async, [this, request] { return Chat(request); });
    }

    StreamHandle ChatStream(const ChatRequest& request, StreamCallback onEvent) override {
        ChatRequest resolved = request;
        Error error;
        ITextLLM* inner = Prepare(resolved, &error);
        if (!inner) {
            auto handle = std::make_shared<StreamHandleBase>();
            if (onEvent) {
                StreamEvent event;
                event.kind  = StreamEventKind::Error;
                event.error = error;
                onEvent(event);
            }
            handle->MarkDone();
            return handle;
        }
        // The flag outlives a stream that outlives this adapter.
        std::shared_ptr<std::atomic<bool>> stale = staleShared_;
        return inner->ChatStream(resolved, [stale, onEvent = std::move(onEvent)](const StreamEvent& ev) {
            if (ev.kind == StreamEventKind::Error && CallsForAnotherLook(ev.error)) {
                stale->store(true);
            }
            if (onEvent) onEvent(ev);
        });
    }

    int32_t CountTokens(const std::string& model, const std::vector<Message>& messages) override {
        Error ignored;
        ITextLLM* inner = Resolve(/*mayStartOrWait=*/false, &ignored);
        if (!inner) return 0;
        std::string chosen = model;
        if (chosen.empty()) {
            std::lock_guard<std::mutex> lock(mutex_);
            chosen = model_;
        }
        return inner->CountTokens(chosen, messages);
    }

    // The OpenAI-adapter delegate; null until the first successful call.
    void* RawProvider() override {
        std::lock_guard<std::mutex> lock(mutex_);
        return inner_.get();
    }

private:
    // Look for the server (again, after a failed call) and build the
    // delegate. `mayStartOrWait`: start colibri when allowed, and wait
    // while its model loads.
    ITextLLM* Resolve(bool mayStartOrWait, Error* outError) const {
        std::lock_guard<std::mutex> lock(mutex_);
        const bool again = staleShared_->exchange(false);
        if (inner_ && !again) return inner_.get();
        // A delegate may still be streaming on another thread: it is kept,
        // not destroyed, until the adapter is.
        if (inner_) retired_.push_back(std::move(inner_));

        const Target target = FindTarget(config_);
        const bool configured          = target.configured;
        const ColibriSetup& setup      = target.setup;
        const bool haveSetup           = target.haveSetup;
        const std::string& setupError  = target.setupError;
        const std::string& baseUrl     = target.baseUrl;
        const std::string& key         = target.key;

        ColibriServerStatus status =
            ProbeColibriServer(baseUrl, key, transport_, kProbeTimeoutMs, /*requireColibri=*/!configured);

        if (mayStartOrWait) {
            bool started = false;
            const bool autostart = OptionBool(config_.providerOptions, kOptAutostart, false);
            if (status.state == ColibriServerState::NotRunning && autostart && !configured &&
                haveSetup && setup.ready) {
                const ColibriCommandResult start = StartColibriServer(setup);
                if (!start.ok) {
                    if (outError) {
                        *outError = MakeError(ErrorCode::ProviderError,
                                              "colibri could not be started: " + start.error,
                                              "start-failed");
                    }
                    return nullptr;
                }
                started = true;
            }
            WaitWhileStarting(status, baseUrl, key, configured, started);
        }

        if (status.state != ColibriServerState::Ready) {
            if (outError) *outError = NotReadyError(status, setup, haveSetup, setupError);
            return nullptr;
        }
        if (status.needsKey) {
            if (outError) {
                *outError = MakeError(ErrorCode::AuthenticationFailed,
                                      status.message + ": give the endpoint that key",
                                      "needs-key");
            }
            return nullptr;
        }
        const std::string model = config_.defaultModel.empty() ? status.modelId : config_.defaultModel;
        if (model.empty()) {
            if (outError) {
                *outError = MakeError(ErrorCode::ModelNotFound, status.message, "no-model");
            }
            return nullptr;
        }

        TextLLMConfig innerConfig = config_;
        innerConfig.baseUrl      = status.baseUrl;
        innerConfig.defaultModel = model;
        innerConfig.providerOptions.erase(kOptSetupHome);
        innerConfig.providerOptions.erase(kOptAutostart);
        innerConfig.providerOptions.erase(kOptStartTimeout);
        if (innerConfig.timeoutMs == ProviderConfig{}.timeoutMs) innerConfig.timeoutMs = kChatTimeoutMs;

        Error createError;
        inner_ = CreateOpenAITextLLM(innerConfig, &createError, transport_);
        if (!inner_) {
            if (outError) {
                *outError = createError.IsOk()
                    ? MakeError(ErrorCode::ProviderError,
                                "could not create the OpenAI-compatible delegate for colibri", "")
                    : createError;
            }
            return nullptr;
        }
        status_    = status;
        model_     = model;
        modelName_ = haveSetup && !configured ? setup.modelName : std::string();
        return inner_.get();
    }

    // Probe until the server is ready, or the wait is over. `started`: this
    // call started it, so a port still closed is Python starting up.
    void WaitWhileStarting(ColibriServerStatus& status, const std::string& baseUrl,
                           const std::string& key, bool configured, bool started) const {
        using Clock = std::chrono::steady_clock;
        const auto begin = Clock::now();
        const int64_t limitMs = std::max<int64_t>(
            0, OptionInt(config_.providerOptions, kOptStartTimeout, kDefaultStartTimeoutMs));
        auto elapsedMs = [&] {
            return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - begin).count();
        };
        auto waiting = [&] {
            if (status.state == ColibriServerState::Loading ||
                status.state == ColibriServerState::Restarting) {
                return true;
            }
            return started && status.state == ColibriServerState::NotRunning &&
                   elapsedMs() < std::min(limitMs, kPortGraceMs);
        };
        while (waiting() && elapsedMs() < limitMs) {
            std::this_thread::sleep_for(std::chrono::milliseconds(kPollIntervalMs));
            status = ProbeColibriServer(baseUrl, key, transport_, kProbeTimeoutMs, !configured);
        }
    }

    static Error NotReadyError(const ColibriServerStatus& status, const ColibriSetup& setup,
                               bool haveSetup, const std::string& setupError) {
        switch (status.state) {
            case ColibriServerState::NotRunning:
                if (!haveSetup) {
                    return MakeError(ErrorCode::NetworkError,
                                     "colibri is not running at " + status.baseUrl +
                                         ", and it is not set up on this computer (" + setupError +
                                         "): install it from https://github.com/JustVugg/colibri",
                                     "not-installed");
                }
                if (!setup.ready) {
                    return MakeError(ErrorCode::NetworkError,
                                     "colibri is not running at " + status.baseUrl +
                                         ", and its setup has not finished (" +
                                         (setup.status.empty() ? std::string("no status") : setup.status) +
                                         "): run colibri's setup again",
                                     "not-installed");
                }
                return MakeError(ErrorCode::NetworkError,
                                 "colibri is not running at " + status.baseUrl +
                                     ": start it with `coli start`",
                                 "not-running");
            case ColibriServerState::Loading:
            case ColibriServerState::Restarting:
                return MakeError(ErrorCode::Timeout, status.message + "; try again once it is ready",
                                 "loading");
            case ColibriServerState::NotColibri:
                return MakeError(ErrorCode::ProviderError, status.message, "not-colibri");
            case ColibriServerState::Unreachable:
            case ColibriServerState::Ready:
                break;
        }
        return MakeError(ErrorCode::NetworkError, status.message, "");
    }

    // Fill in the model the caller left empty.
    ITextLLM* Prepare(ChatRequest& request, Error* outError) const {
        ITextLLM* inner = Resolve(/*mayStartOrWait=*/true, outError);
        if (!inner) return nullptr;
        if (request.model.empty()) {
            std::lock_guard<std::mutex> lock(mutex_);
            request.model = model_;
        }
        return inner;
    }

    TextLLMConfig config_;
    std::shared_ptr<ITransport> transport_;

    mutable std::mutex mutex_;
    mutable std::unique_ptr<ITextLLM> inner_;
    mutable std::vector<std::unique_ptr<ITextLLM>> retired_;
    mutable ColibriServerStatus status_;
    mutable std::string model_;
    mutable std::string modelName_;
    // Set after a call that failed in a way that calls for another look;
    // shared, as a stream may outlive the adapter.
    std::shared_ptr<std::atomic<bool>> staleShared_ = std::make_shared<std::atomic<bool>>(false);
};

bool EnsureTransport(std::shared_ptr<ITransport>& transport, Error* outError) {
    if (transport) return true;
#ifdef ULTRAAI_HAS_ULTRANET
    transport = std::make_shared<UltraNetTransport>();
    return true;
#else
    if (outError) {
        *outError = MakeError(ErrorCode::NetworkError,
                              "the colibri adapter needs a transport: build with "
                              "ULTRAAI_USE_ULTRANET=ON or inject one",
                              "");
    }
    return false;
#endif
}

} // namespace

std::unique_ptr<ITextLLM> CreateColibriTextLLM(const TextLLMConfig& config, Error* outError,
                                               std::shared_ptr<ITransport> transport) {
    if (!EnsureTransport(transport, outError)) return nullptr;
    return std::make_unique<ColibriTextLLM>(config, std::move(transport));
}

ColibriServerStatus ProbeColibriServerFor(const TextLLMConfig& config,
                                          std::shared_ptr<ITransport> transport, int timeoutMs) {
    const Target target = FindTarget(config);
    return ProbeColibriServer(target.baseUrl, target.key, std::move(transport), timeoutMs,
                              /*requireColibri=*/!target.configured);
}

bool ColibriTakesDefaultRoute(const TextLLMConfig& config, Error* outError) {
    ColibriSetup setup;
    std::string setupError;
    if (!ReadColibriSetup(setup, &setupError, OptionString(config.providerOptions, kOptSetupHome))) {
        if (outError) {
            *outError = MakeError(ErrorCode::ModelNotFound,
                                  "colibri is not set up on this computer (" + setupError + ")",
                                  "not-installed");
        }
        return false;
    }
    if (!setup.ready) {
        if (outError) {
            *outError = MakeError(ErrorCode::ModelNotFound,
                                  "colibri's setup has not finished (" +
                                      (setup.status.empty() ? std::string("no status") : setup.status) + ")",
                                  "not-installed");
        }
        return false;
    }
    return true;
}

} // namespace UltraAI

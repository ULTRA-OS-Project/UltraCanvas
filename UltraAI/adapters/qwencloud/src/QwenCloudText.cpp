// UltraAI/adapters/qwencloud/src/QwenCloudText.cpp
// Hosted Qwen chat and embeddings, over the service's OpenAI-compatible
// surface. The wire protocol is the OpenAI adapter's; what lives here is the
// service's address, the key it always needs, its models, its error codes and
// its limit of ten texts per embedding request.
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "UltraAIQwenCloud.h"

#include "QwenCloudInternal.h"
#include "UltraAIOpenAI.h"
#include "UltraAIStreamHandleBase.h"

#include <algorithm>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace UltraAI {

namespace {

using namespace qwencloud_detail;

constexpr size_t kEmbeddingBatch = 10;   // the service's limit per request

// The OpenAI-adapter instance both classes delegate to, built once the key is
// known: against a custom address that adapter would send a request without
// one, and the user would read the service's refusal instead of what to do.
template <typename Inner>
class Delegate {
public:
    using Factory = std::unique_ptr<Inner> (*)(const ProviderConfig&, Error*,
                                               std::shared_ptr<ITransport>);

    Delegate(ProviderConfig config, std::shared_ptr<ITransport> transport,
             Factory factory)
        : config_(std::move(config)), transport_(std::move(transport)),
          factory_(factory) {}

    Inner* Get(Error* outError) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (inner_) return inner_.get();

        ProviderConfig inner = config_;
        if (!key_.Resolve(config_, inner.apiKey, outError)) return nullptr;
        inner.apiKeyVaultRef.clear();
        inner.baseUrl = ServiceHost(config_.baseUrl) + "/compatible-mode";
        inner_ = factory_(inner, outError, transport_);
        return inner_.get();
    }

    Inner* Current() {
        std::lock_guard<std::mutex> lock(mutex_);
        return inner_.get();
    }

private:
    ProviderConfig config_;
    std::shared_ptr<ITransport> transport_;
    Factory factory_;
    KeyHolder key_;
    std::mutex mutex_;
    std::unique_ptr<Inner> inner_;
};

// ---------------------------------------------------------------------
// ITextLLM
// ---------------------------------------------------------------------

class QwenCloudTextLLM : public ITextLLM {
public:
    QwenCloudTextLLM(TextLLMConfig config, std::shared_ptr<ITransport> transport)
        : model_(config.defaultModel.empty() ? kDefaultChatModel
                                             : config.defaultModel),
          delegate_(std::move(config), std::move(transport),
                    &CreateOpenAITextLLM) {}

    ProviderCapabilities GetCapabilities() const override {
        ProviderCapabilities caps;
        caps.providerId         = kProviderId;
        caps.supportsStreaming  = true;
        caps.supportsTools      = true;
        caps.supportsVision     = true;
        caps.supportsEmbeddings = true;   // CreateQwenCloudEmbeddings

        auto add = [&caps](const std::string& id, const std::string& name,
                           int32_t context, int32_t output) {
            for (const ModelInfo& known : caps.models) {
                if (known.id == id) return;
            }
            ModelInfo model;
            model.id                = id;
            model.displayName       = name;
            model.contextWindow     = context;
            model.maxOutputTokens   = output;
            model.supportsVision    = context > 0;
            model.supportsTools     = true;
            model.supportsStreaming = true;
            model.supportsJsonSchema = true;
            caps.models.push_back(std::move(model));
        };
        // Any model id of the service works; these are its current general
        // ones. A configured model that is not among them comes first, with
        // nothing claimed about its limits.
        static const struct { const char* id; const char* name; int32_t output; }
        kModels[] = {
            {"qwen3.8-flash", "Qwen3.8 Flash", 131072},
            {"qwen3.8-max",   "Qwen3.8 Max",   131072},
            {"qwen4-max",     "Qwen4 Max",     131072},
            {"qwen3.7-plus",  "Qwen3.7 Plus",   65536},
            {"qwen3.7-flash", "Qwen3.7 Flash", 131072},
        };
        for (const auto& m : kModels) {
            if (model_ == m.id) add(m.id, m.name, 1000000, m.output);
        }
        if (caps.models.empty()) add(model_, model_, 0, 0);
        for (const auto& m : kModels) add(m.id, m.name, 1000000, m.output);
        return caps;
    }

    ChatResponse Chat(const ChatRequest& request) override {
        ChatResponse out;
        ITextLLM* inner = delegate_.Get(&out.error);
        if (!inner) return out;
        out = inner->Chat(WithModel(request));
        RefineError(out.error);
        return out;
    }

    std::future<ChatResponse> ChatAsync(const ChatRequest& request) override {
        return std::async(std::launch::async,
                          [this, request] { return Chat(request); });
    }

    StreamHandle ChatStream(const ChatRequest& request,
                            StreamCallback onEvent) override {
        Error error;
        ITextLLM* inner = delegate_.Get(&error);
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
        return inner->ChatStream(
            WithModel(request),
            [onEvent = std::move(onEvent)](const StreamEvent& event) {
                if (!onEvent) return;
                if (event.kind != StreamEventKind::Error) {
                    onEvent(event);
                    return;
                }
                StreamEvent refined = event;
                RefineError(refined.error);
                onEvent(refined);
            });
    }

    // An estimate that needs no key, by the same rule as the OpenAI adapter:
    // about four bytes to a token.
    int32_t CountTokens(const std::string& model,
                        const std::vector<Message>& messages) override {
        (void)model;
        size_t bytes = 0;
        for (const Message& message : messages) {
            bytes += message.text.size();
            for (const ContentPart& part : message.parts) {
                if (const auto* text = std::get_if<TextPart>(&part)) {
                    bytes += text->text.size();
                }
            }
        }
        return static_cast<int32_t>(bytes / 4);
    }

    void* RawProvider() override { return delegate_.Current(); }

private:
    ChatRequest WithModel(ChatRequest request) const {
        if (request.model.empty()) request.model = model_;
        return request;
    }

    std::string model_;
    Delegate<ITextLLM> delegate_;
};

// ---------------------------------------------------------------------
// IEmbeddings
// ---------------------------------------------------------------------

class QwenCloudEmbeddings : public IEmbeddings {
public:
    QwenCloudEmbeddings(EmbeddingsConfig config,
                        std::shared_ptr<ITransport> transport)
        : model_(config.defaultModel.empty() ? kDefaultEmbeddingModel
                                             : config.defaultModel),
          delegate_(std::move(config), std::move(transport),
                    &CreateOpenAIEmbeddings) {}

    EmbeddingProviderCapabilities GetCapabilities() const override {
        EmbeddingProviderCapabilities caps;
        caps.providerId   = kProviderId;
        caps.maxBatchSize = static_cast<int32_t>(kEmbeddingBatch);

        EmbeddingModelInfo model;
        model.id                         = kDefaultEmbeddingModel;
        model.displayName                = "Text Embedding v4 (Qwen3)";
        model.maxInputTokens             = 8192;
        model.outputDimensions           = 1024;   // 64 .. 2048 on request
        model.supportsVariableDimensions = true;
        caps.models.push_back(std::move(model));
        return caps;
    }

    EmbeddingResponse Embed(const EmbeddingRequest& request) override {
        EmbeddingResponse out;
        if (request.input.empty()) {
            out.error.code    = ErrorCode::InvalidRequest;
            out.error.message = "EmbeddingRequest::input is empty";
            return out;
        }
        IEmbeddings* inner = delegate_.Get(&out.error);
        if (!inner) return out;

        EmbeddingRequest part = request;
        if (part.model.empty()) part.model = model_;
        for (size_t start = 0; start < request.input.size();
             start += kEmbeddingBatch) {
            const size_t end = std::min(start + kEmbeddingBatch,
                                        request.input.size());
            part.input.assign(request.input.begin() + static_cast<std::ptrdiff_t>(start),
                              request.input.begin() + static_cast<std::ptrdiff_t>(end));
            EmbeddingResponse answer = inner->Embed(part);
            if (!answer.error.IsOk()) {
                out.embeddings.clear();
                out.error = answer.error;
                RefineError(out.error);
                return out;
            }
            out.model = answer.model;
            out.usage.inputTokens += answer.usage.inputTokens;
            std::move(answer.embeddings.begin(), answer.embeddings.end(),
                      std::back_inserter(out.embeddings));
        }
        return out;
    }

    std::future<EmbeddingResponse> EmbedAsync(
        const EmbeddingRequest& request) override {
        return std::async(std::launch::async,
                          [this, request] { return Embed(request); });
    }

    void* RawProvider() override { return delegate_.Current(); }

private:
    std::string model_;
    Delegate<IEmbeddings> delegate_;
};

} // namespace

std::unique_ptr<ITextLLM> CreateQwenCloudTextLLM(
    const TextLLMConfig& config,
    Error* outError,
    std::shared_ptr<ITransport> transport) {
    if (!EnsureTransport(transport, outError)) return nullptr;
    return std::make_unique<QwenCloudTextLLM>(WithCredential(config),
                                              std::move(transport));
}

std::unique_ptr<IEmbeddings> CreateQwenCloudEmbeddings(
    const EmbeddingsConfig& config,
    Error* outError,
    std::shared_ptr<ITransport> transport) {
    if (!EnsureTransport(transport, outError)) return nullptr;
    return std::make_unique<QwenCloudEmbeddings>(WithCredential(config),
                                                 std::move(transport));
}

} // namespace UltraAI

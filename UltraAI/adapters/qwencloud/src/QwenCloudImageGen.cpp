// UltraAI/adapters/qwencloud/src/QwenCloudImageGen.cpp
// Hosted Qwen images (qwen-image): making a picture from a prompt and editing
// one, both a synchronous POST {host}/api/v1/services/aigc/
// multimodal-generation/generation. The answer holds addresses, which the
// adapter downloads unless the caller wants them.
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "UltraAIQwenCloud.h"

#include "QwenCloudInternal.h"
#include "UltraAIStreamHandleBase.h"

#include <future>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraAI {

namespace {

using namespace qwencloud_detail;

// The request is answered when the pictures are finished, which can take
// longer than the interface's general default of a minute.
constexpr int kImageTimeoutMs = 300000;

// The API's seeds are 0 .. 2^31 - 1.
constexpr uint64_t kMaxSeed = 2147483647;

std::string ImageMime(const TransportResponse& resp) {
    const std::string& b = resp.body;
    if (StartsWith(b, "\x89PNG"))                  return "image/png";
    if (StartsWith(b, "\xFF\xD8\xFF"))             return "image/jpeg";
    if (StartsWith(b, "RIFF") && b.size() > 12 &&
        b.compare(8, 4, "WEBP") == 0)              return "image/webp";
    const std::string header = Lower(resp.GetHeader("content-type"));
    return StartsWith(header, "image/") ? header.substr(0, header.find(';'))
                                        : "image/png";
}

class QwenCloudImageGen : public IImageGen {
public:
    QwenCloudImageGen(ImageGenConfig config,
                      std::shared_ptr<ITransport> transport)
        : config_(std::move(config)), transport_(std::move(transport)),
          host_(ServiceHost(config_.baseUrl)) {
        if (config_.timeoutMs == ProviderConfig{}.timeoutMs) {
            config_.timeoutMs = kImageTimeoutMs;
        }
    }

    ImageGenProviderCapabilities GetCapabilities() const override {
        ImageGenProviderCapabilities caps;
        caps.providerId    = kProviderId;
        caps.outputFormats = {ImageFormat::Png};
        static const struct { const char* id; const char* name; } kModels[] = {
            {"qwen-image-3.0",     "Qwen-Image 3.0"},
            {"qwen-image-3.0-pro", "Qwen-Image 3.0 Pro"},
            {"qwen-image-2.0",     "Qwen-Image 2.0"},
            {"qwen-image-2.0-pro", "Qwen-Image 2.0 Pro"},
        };
        for (const auto& known : kModels) {
            ImageGenModelInfo model;
            model.id                = known.id;
            model.displayName       = known.name;
            model.supportedModes    = {ImageGenMode::TextToImage,
                                       ImageGenMode::ImageToImage,
                                       ImageGenMode::Variation};
            model.supportedControls = {ControlType::Reference};
            model.supportedSizes    = {{1024, 1024}, {1792, 1024},
                                       {1024, 1792}, {2048, 2048}};
            model.maxBatch          = 6;
            caps.models.push_back(std::move(model));
        }
        return caps;
    }

    ImageGenResponse Generate(const ImageGenRequest& request) override {
        ImageGenResponse out;
        json body;
        if (!BuildBody(request, body, &out.error)) return out;
        out.model = Str(body, "model");

        std::string key;
        if (!key_.Resolve(config_, key, &out.error)) return out;

        json answer;
        if (!PostJson(*transport_, host_ + kGenerationPath, key,
                      config_.timeoutMs, body, answer, &out.error)) {
            return out;
        }

        // {"output":{"choices":[{"message":{"content":[{"image":"<url>"}]}}]}}
        std::vector<std::string> urls;
        const json output = answer.value("output", json::object());
        if (output.is_object() && output.contains("choices")) {
            for (const auto& choice : output["choices"]) {
                if (!choice.is_object() || !choice.contains("message")) continue;
                const json& message = choice["message"];
                if (!message.is_object() || !message.contains("content") ||
                    !message["content"].is_array()) {
                    continue;
                }
                for (const auto& part : message["content"]) {
                    std::string url = Str(part, "image");
                    if (!url.empty()) urls.push_back(std::move(url));
                }
            }
        }
        if (urls.empty()) {
            out.error.code    = ErrorCode::ProviderError;
            out.error.message = "the Qwen image answer carried no pictures";
            return out;
        }

        for (const std::string& url : urls) {
            GeneratedImage image;
            image.image.url = url;
            image.seed      = Seed(request);
            if (!request.returnAsUrl) {
                TransportResponse file;
                if (!Download(*transport_, url, config_.timeoutMs, file,
                              &out.error)) {
                    out.images.clear();
                    return out;
                }
                image.image.bytes.assign(file.body.begin(), file.body.end());
                image.image.mimeType = ImageMime(file);
            }
            out.images.push_back(std::move(image));
        }
        out.usage.units = static_cast<int32_t>(out.images.size());
        return out;
    }

    std::future<ImageGenResponse> GenerateAsync(
        const ImageGenRequest& request) override {
        return std::async(std::launch::async,
                          [this, request] { return Generate(request); });
    }

    // The endpoint is synchronous; the job API is offered so callers can use
    // one code path across providers.
    StreamHandle GenerateJob(const ImageGenRequest& request,
                             ImageJobCallback onEvent) override {
        auto handle = std::make_shared<StreamHandleBase>();
        if (onEvent) {
            ImageJobEvent queued;
            queued.kind = ImageJobEventKind::Queued;
            onEvent(queued);
        }

        ImageGenResponse response = Generate(request);
        if (onEvent && !handle->IsCancelled()) {
            ImageJobEvent event;
            if (response.error.IsOk()) {
                event.kind     = ImageJobEventKind::Completed;
                event.progress = 1.0;
                event.result   = std::move(response);
            } else {
                event.kind  = ImageJobEventKind::Error;
                event.error = response.error;
            }
            onEvent(event);
        }
        handle->MarkDone();
        return handle;
    }

private:
    static uint64_t Seed(const ImageGenRequest& request) {
        return request.seed ? *request.seed & kMaxSeed : 0;
    }

    bool BuildBody(const ImageGenRequest& request, json& body,
                   Error* outError) const {
        auto reject = [outError](ErrorCode code, const std::string& message) {
            if (outError) { outError->code = code; outError->message = message; }
            return false;
        };

        if (request.prompt.empty()) {
            return reject(ErrorCode::InvalidRequest,
                          "ImageGenRequest::prompt is empty");
        }
        if (request.maskImage) {
            return reject(ErrorCode::UnsupportedFormat,
                          "Qwen edits a whole picture by its prompt and takes "
                          "no mask");
        }

        // The pictures first, then what to do with them.
        json content = json::array();
        auto addImage = [&content](const MediaBlob& blob) {
            const std::string reference = MediaReference(blob, "image/png");
            if (reference.empty()) return false;
            content.push_back(json{{"image", reference}});
            return true;
        };

        switch (request.mode) {
            case ImageGenMode::TextToImage:
                break;
            case ImageGenMode::ImageToImage:
            case ImageGenMode::Variation:
                if (!request.sourceImage || !addImage(*request.sourceImage)) {
                    return reject(ErrorCode::InvalidRequest,
                                  "editing a picture needs "
                                  "ImageGenRequest::sourceImage, with bytes "
                                  "or a url");
                }
                break;
            default:
                return reject(ErrorCode::UnsupportedFormat,
                              "Qwen images support TextToImage, ImageToImage "
                              "and Variation");
        }
        for (const ControlImage& control : request.controlImages) {
            if (control.type != ControlType::Reference) {
                return reject(ErrorCode::UnsupportedFormat,
                              "Qwen images take reference pictures, no other "
                              "control type");
            }
            if (!addImage(control.image)) {
                return reject(ErrorCode::InvalidRequest,
                              "a reference picture has neither bytes nor a url");
            }
        }
        content.push_back(json{{"text", request.prompt}});

        json parameters = json::object();
        if (request.count > 0) parameters["n"] = request.count;
        if (request.width > 0 && request.height > 0) {
            parameters["size"] = std::to_string(request.width) + "*" +
                                 std::to_string(request.height);
        }
        if (!request.negativePrompt.empty()) {
            parameters["negative_prompt"] = request.negativePrompt;
        }
        if (request.seed) parameters["seed"] = Seed(request);
        ApplyOptions(parameters, config_.providerOptions);
        ApplyOptions(parameters, request.options);

        body["model"] = !request.model.empty()        ? request.model
                      : !config_.defaultModel.empty() ? config_.defaultModel
                                                      : kDefaultImageModel;
        body["input"]["messages"] = json::array(
            {json{{"role", "user"}, {"content", std::move(content)}}});
        body["parameters"] = std::move(parameters);
        return true;
    }

    ImageGenConfig config_;
    std::shared_ptr<ITransport> transport_;
    std::string host_;
    KeyHolder key_;
};

} // namespace

std::unique_ptr<IImageGen> CreateQwenCloudImageGen(
    const ImageGenConfig& config,
    Error* outError,
    std::shared_ptr<ITransport> transport) {
    if (!EnsureTransport(transport, outError)) return nullptr;
    return std::make_unique<QwenCloudImageGen>(WithCredential(config),
                                               std::move(transport));
}

} // namespace UltraAI

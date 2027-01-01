// UltraAI/adapters/sdcpp/src/StableDiffusionCppImageGen.cpp
// sd-server's job API: POST /sdcpp/v1/img_gen answers with a job, GET
// /sdcpp/v1/jobs/{id} tells how far it is and, at the end, carries the
// pictures; POST /sdcpp/v1/jobs/{id}/cancel ends it.
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraAI Module

#include "UltraAIStableDiffusionCpp.h"

#include "UltraAIBase64.h"
#include "UltraAICredentials.h"
#include "UltraAIHttpError.h"
#include "UltraAIImageBytes.h"
#include "UltraAIJobPoll.h"
#include "UltraAIOwnUse.h"
#include "UltraAIStreamHandleBase.h"
#ifdef ULTRAAI_HAS_ULTRANET
#include "UltraAIUltraNetTransport.h"
#endif

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <future>
#include <random>
#include <string>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace UltraAI {

namespace {

using nlohmann::json;

constexpr const char* kProviderId     = "stable-diffusion-cpp";
constexpr const char* kDefaultBaseUrl = "http://127.0.0.1:1234";

// Widths and heights are multiples of this (the picture decoder's 8 times
// the model's patches of 2).
constexpr int32_t kSizeStep       = 16;
constexpr int32_t kSmallestSide   = 64;
constexpr int64_t kMostPixels     = 4LL * 1024 * 1024;
constexpr int32_t kUsualSide      = 1024;
constexpr int32_t kMostPictures   = 8;
// The last step, from the model's picture to pixels, takes memory with the
// pixels: 2 to 5 GB for a megapixel. Done in tiles it takes next to none, but
// the tiles differ in colour and show as lines in a plain sky: only for
// pictures too large to go through it whole.
constexpr int     kMostPixelsWhole = 2 * 1024 * 1024;

// The general default of a minute is no time for a picture on a CPU.
constexpr int kPictureTimeoutMs   = 30 * 60 * 1000;
// A question about the job is answered at once; the finished pictures come
// with the last answer.
constexpr int kAnswerTimeoutMs    = 30 * 1000;
// So many questions in a row without an answer: the engine is gone.
constexpr int kMostLostAnswers    = 5;

bool Reject(Error* outError, ErrorCode code, const std::string& message) {
    if (outError) { *outError = Error{}; outError->code = code; outError->message = message; }
    return false;
}

const OptionValue* FindOption(const OptionsMap& first, const OptionsMap& second, const char* key) {
    auto it = first.find(key);
    if (it != first.end()) return &it->second;
    it = second.find(key);
    return it == second.end() ? nullptr : &it->second;
}

bool BoolOption(const OptionValue* value, bool fallback) {
    if (!value) return fallback;
    if (const bool* b = std::get_if<bool>(value)) return *b;
    if (const int64_t* i = std::get_if<int64_t>(value)) return *i != 0;
    return fallback;
}

int IntOption(const OptionValue* value, int fallback) {
    if (!value) return fallback;
    if (const int64_t* i = std::get_if<int64_t>(value)) return static_cast<int>(*i);
    return fallback;
}

std::string TextOption(const OptionValue* value) {
    if (!value) return {};
    const std::string* s = std::get_if<std::string>(value);
    return s ? *s : std::string();
}

std::string Text(const json& object, const char* key) {
    if (!object.is_object()) return {};
    const auto it = object.find(key);
    return it != object.end() && it->is_string() ? it->get<std::string>() : std::string();
}

int32_t Number(const json& object, const char* key) {
    if (!object.is_object()) return 0;
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number()) return 0;
    const double value = it->get<double>();
    return value > 0 && value < 2147483647.0 ? static_cast<int32_t>(value) : 0;
}

// What the server says is wrong: {"error":"..."} or {"error":{"message":"..."}}.
std::string ServerMessage(const std::string& body) {
    const json answer = json::parse(body, nullptr, false);
    if (answer.is_object() && answer.contains("error")) {
        const json& error = answer["error"];
        if (error.is_string()) return error.get<std::string>();
        const std::string message = Text(error, "message");
        if (!message.empty()) return message;
    }
    return body.substr(0, 300);
}

int32_t OnGrid(double side) {
    return std::max(kSmallestSide, static_cast<int32_t>(std::lround(side / kSizeStep)) * kSizeStep);
}

// How far the whole work is, 0..1, from the engine's account of its stage.
// Sampling is the long part; the rest is given the share it takes on a CPU.
// `sampled` says whether that is behind: tiles come before it (a picture read)
// and after it (the picture written).
double Fraction(const json& progress, int32_t pictures, bool sampled) {
    const std::string stage = Text(progress, "stage");
    const double total = Number(progress, "total");
    const double part  = total > 0 ? std::min(1.0, Number(progress, "completed") / total) : 0.0;
    if (stage == "loading")      return 0.05 * part;
    if (stage == "preparing")    return 0.05;
    if (stage == "conditioning") return 0.07;
    if (stage == "vae_encode")   return 0.10;
    if (stage == "sampling") {
        const double done = std::max(0, Number(progress, "pass") - 1) + part;
        return 0.15 + 0.70 * std::min(1.0, done / std::max(1, pictures));
    }
    if (stage == "vae_decode")   return 0.86;
    if (stage == "tiling")       return sampled ? 0.86 + 0.11 * part : 0.10;
    if (stage == "encoding")     return 0.97;
    return 0.0;
}

// All a job needs, by value: it outlives the adapter that started it.
struct Work {
    std::shared_ptr<ITransport> transport;
    std::string baseUrl;
    std::string key;
    std::string body;
    std::string model;          // the response's `model`
    std::string madeWith;       // the program named in the picture
    AIPictureOrigin origin = AIPictureOrigin::Made;
    int32_t  pictures  = 1;
    uint64_t seed      = 0;
    int timeoutMs      = kPictureTimeoutMs;
    int pollIntervalMs = 500;
};

TransportResponse Exchange(const Work& work, const char* method, const std::string& path, const std::string& body,
                           Error* outError) {
    TransportRequest request;
    request.method    = method;
    request.url       = work.baseUrl + path;
    request.body      = body;
    request.timeoutMs = kAnswerTimeoutMs;
    if (!body.empty()) request.headers.emplace_back("Content-Type", "application/json");
    if (!work.key.empty()) request.headers.emplace_back("Authorization", "Bearer " + work.key);
    return work.transport->Request(request, outError);
}

using Emit = std::function<void(const ImageJobEvent&)>;

ImageGenResponse Run(const Work& work, const std::function<bool()>& isCancelled, const Emit& emit) {
    ImageGenResponse out;
    out.model = work.model;

    Error lost;
    const TransportResponse accepted = Exchange(work, "POST", "/sdcpp/v1/img_gen", work.body, &lost);
    if (!lost.IsOk()) { out.error = lost; return out; }
    if (accepted.statusCode >= 400) {
        out.error = MapHttpStatus(accepted.statusCode, ServerMessage(accepted.body));
        return out;
    }
    const std::string id = Text(json::parse(accepted.body, nullptr, false), "id");
    // The id becomes part of an address.
    if (id.empty() || id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") !=
                          std::string::npos) {
        Reject(&out.error, ErrorCode::ProviderError, "the picture engine's answer names no job");
        return out;
    }
    const std::string job = "/sdcpp/v1/jobs/" + id;

    json    finished;
    double  shown = 0.0;
    int32_t shownStep = 0, shownPass = 0, shownPreview = 0;
    bool    sampled = false;
    int     lostAnswers = 0;
    const auto poll = [&](Error* outError) {
        Error gone;
        const TransportResponse answer = Exchange(work, "GET", job, "", &gone);
        if (!gone.IsOk()) {
            if (outError) *outError = gone;
            return ++lostAnswers >= kMostLostAnswers ? JobPollState::Failed : JobPollState::Pending;
        }
        lostAnswers = 0;
        if (answer.statusCode >= 400) {
            if (outError) {
                *outError = MapHttpStatus(answer.statusCode, ServerMessage(answer.body));
                // Not a model: the engine was started anew and knows the job no more.
                if (answer.statusCode == 404) outError->code = ErrorCode::ProviderError;
            }
            return JobPollState::Failed;
        }
        json state = json::parse(answer.body, nullptr, false);
        const std::string status = Text(state, "status");
        if (status == "completed") {
            finished = std::move(state);
            return JobPollState::Completed;
        }
        if (status == "failed" || status == "cancelled") {
            const json error = state.contains("error") ? state["error"] : json();
            const std::string message = Text(error, "message");
            Reject(outError, status == "cancelled" ? ErrorCode::Cancelled : ErrorCode::ProviderError,
                   message.empty() ? "the picture engine gave up without saying why" : message);
            if (outError) outError->providerCode = Text(error, "code");
            return JobPollState::Failed;
        }
        if (!emit || !state.is_object()) return JobPollState::Pending;

        const json progress = state.contains("progress") ? state["progress"] : json();
        const bool sampling = Text(progress, "stage") == "sampling";
        const int32_t step  = sampling ? Number(progress, "completed") : 0;
        const int32_t pass  = sampling ? Number(progress, "pass") : 0;
        sampled = sampled || sampling;
        const double  now   = Fraction(progress, work.pictures, sampled);
        if (now > shown || (sampling && (step != shownStep || pass != shownPass))) {
            shown = std::max(shown, now);
            if (sampling) { shownStep = step; shownPass = pass; }
            ImageJobEvent event;
            event.kind       = ImageJobEventKind::InProgress;
            event.progress   = shown;
            event.step       = step;
            event.totalSteps = sampling ? Number(progress, "total") : 0;
            emit(event);
        }
        const json preview = state.contains("preview") ? state["preview"] : json();
        const int32_t at = Number(preview, "pass") * 1000 + Number(preview, "step");
        if (at > shownPreview) {
            shownPreview = at;
            bool ok = false;
            MediaBlob picture;
            picture.bytes    = Base64Decode(Text(preview, "b64_json"), &ok);
            picture.mimeType = ImageMimeOf(picture.bytes);
            if (ok && !picture.mimeType.empty()) {
                ImageJobEvent event;
                event.kind     = ImageJobEventKind::PreviewImage;
                event.progress = shown;
                event.preview  = std::move(picture);
                emit(event);
            }
        }
        return JobPollState::Pending;
    };

    JobPollOptions options;
    options.initialDelayMs = std::min(200, work.pollIntervalMs);
    options.intervalMs     = work.pollIntervalMs;
    options.maxIntervalMs  = work.pollIntervalMs;
    options.timeoutMs      = work.timeoutMs;
    const JobPollOutcome outcome = RunJobPoll(options, isCancelled, poll, &out.error);
    if (outcome == JobPollOutcome::Cancelled || outcome == JobPollOutcome::TimedOut) {
        // Nobody waits for it: the engine is not to go on for minutes.
        Error ignored;
        Exchange(work, "POST", job + "/cancel", "{}", &ignored);
    }
    if (outcome != JobPollOutcome::Completed) return out;

    const json result = finished.contains("result") ? finished["result"] : json();
    if (result.is_object() && result.contains("images") && result["images"].is_array()) {
        for (const json& entry : result["images"]) {
            bool ok = false;
            GeneratedImage picture;
            picture.image.bytes    = Base64Decode(Text(entry, "b64_json"), &ok);
            picture.image.mimeType = ImageMimeOf(picture.image.bytes);
            if (!ok || picture.image.mimeType.empty()) continue;
            picture.seed = work.seed + static_cast<uint64_t>(Number(entry, "index"));
            MarkAsMadeByAI(picture.image.bytes, work.origin, work.madeWith);
            out.images.push_back(std::move(picture));
        }
    }
    if (out.images.empty()) {
        Reject(&out.error, ErrorCode::ProviderError, "the picture engine finished without a picture");
        return out;
    }
    out.usage.units = static_cast<int32_t>(out.images.size());
    return out;
}

class StableDiffusionCppImageGen : public IImageGen {
public:
    StableDiffusionCppImageGen(ImageGenConfig config, std::shared_ptr<ITransport> transport)
        : config_(std::move(config)), transport_(std::move(transport)) {
        baseUrl_ = config_.baseUrl.empty() ? kDefaultBaseUrl : config_.baseUrl;
        while (!baseUrl_.empty() && baseUrl_.back() == '/') baseUrl_.pop_back();
    }

    ImageGenProviderCapabilities GetCapabilities() const override {
        ImageGenProviderCapabilities caps;
        caps.providerId    = kProviderId;
        caps.outputFormats = {ImageFormat::Png, ImageFormat::Jpeg};
        // The server runs the one model it was started with, whatever its name.
        ImageGenModelInfo model;
        model.id                = config_.defaultModel.empty() ? "sd-cpp-local" : config_.defaultModel;
        model.displayName       = config_.defaultModel.empty() ? "stable-diffusion.cpp" : config_.defaultModel;
        model.supportedModes    = {ImageGenMode::TextToImage, ImageGenMode::ImageToImage, ImageGenMode::Inpaint,
                                   ImageGenMode::Variation};
        model.supportedControls = {ControlType::Reference};
        model.supportedSizes    = {{512, 512}, {768, 768}, {1024, 1024}, {1216, 832}, {832, 1216}};
        model.maxBatch          = kMostPictures;
        model.runsLocally       = true;
        caps.models.push_back(std::move(model));
        return caps;
    }

    ImageGenResponse Generate(const ImageGenRequest& request) override {
        ImageGenResponse out;
        Work work;
        if (!Prepare(request, false, work, &out.error)) return out;
        const std::shared_ptr<void> use = OwnUse::Begin();
        return Run(work, nullptr, nullptr);
    }

    std::future<ImageGenResponse> GenerateAsync(const ImageGenRequest& request) override {
        return std::async(std::launch::async, [this, request] { return Generate(request); });
    }

    StreamHandle GenerateJob(const ImageGenRequest& request, ImageJobCallback onEvent) override {
        auto handle = std::make_shared<StreamHandleBase>();
        Work work;
        Error error;
        if (!Prepare(request, true, work, &error)) {
            if (onEvent) {
                ImageJobEvent event;
                event.kind  = ImageJobEventKind::Error;
                event.error = error;
                onEvent(event);
            }
            handle->MarkDone();
            return handle;
        }
        // Whose request it is is known on the caller's thread.
        std::shared_ptr<void> use = OwnUse::Begin();
        std::thread([handle, work = std::move(work), onEvent = std::move(onEvent), use = std::move(use)] {
            if (onEvent) {
                ImageJobEvent queued;
                queued.kind = ImageJobEventKind::Queued;
                onEvent(queued);
            }
            ImageGenResponse response = Run(work, [handle] { return handle->IsCancelled(); }, onEvent);
            if (onEvent) {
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
        }).detach();
        return handle;
    }

private:
    // A picture as the engine takes it.
    static bool Encoded(const MediaBlob& picture, const char* what, std::string& outText, Error* outError) {
        if (picture.bytes.empty()) {
            return Reject(outError, ErrorCode::InvalidRequest, std::string(what) + " has no bytes; the engine fetches no addresses");
        }
        const std::string mime = ImageMimeOf(picture.bytes);
        if (mime != "image/png" && mime != "image/jpeg") {
            return Reject(outError, ErrorCode::UnsupportedFormat, std::string(what) + " is neither PNG nor JPEG, the formats the engine reads");
        }
        outText = Base64Encode(picture.bytes);
        return true;
    }

    // The picture's size: what was asked for, or the shape of the picture to
    // change, or the usual square.
    static bool Size(const ImageGenRequest& request, int32_t& outWidth, int32_t& outHeight, Error* outError) {
        double width = request.width, height = request.height;
        if (width < 0 || height < 0) return Reject(outError, ErrorCode::InvalidRequest, "a picture's size cannot be negative");
        if (width == 0 && height == 0) {
            int32_t w = 0, h = 0;
            if (request.mode != ImageGenMode::TextToImage && request.sourceImage &&
                ImageSizeOf(request.sourceImage->bytes, w, h)) {
                const double scale = std::min(1.0, std::sqrt(static_cast<double>(kUsualSide) * kUsualSide /
                                                             (static_cast<double>(w) * h)));
                width  = w * scale;
                height = h * scale;
            } else {
                width = height = kUsualSide;
            }
        } else if (width == 0) {
            width = height;
        } else if (height == 0) {
            height = width;
        }
        if (width * height > static_cast<double>(kMostPixels)) {
            return Reject(outError, ErrorCode::InvalidRequest, "a picture of more than 4 megapixels is more than the models make");
        }
        outWidth  = OnGrid(width);
        outHeight = OnGrid(height);
        return true;
    }

    bool Prepare(const ImageGenRequest& request, bool job, Work& work, Error* outError) const {
        if (request.prompt.empty()) return Reject(outError, ErrorCode::InvalidRequest, "ImageGenRequest::prompt is empty");
        if (request.outputFormat == ImageFormat::Webp) {
            return Reject(outError, ErrorCode::UnsupportedFormat, "the picture engine writes PNG and JPEG");
        }
        if (request.count < 0 || request.count > kMostPictures) {
            return Reject(outError, ErrorCode::InvalidRequest, "at most 8 pictures can be made with one request");
        }

        json body = json::object();
        json references = json::array();
        std::string encoded;
        switch (request.mode) {
            case ImageGenMode::TextToImage:
                break;
            case ImageGenMode::ImageToImage:
            case ImageGenMode::Variation:
                if (!request.sourceImage) {
                    return Reject(outError, ErrorCode::InvalidRequest, "changing a picture needs ImageGenRequest::sourceImage");
                }
                if (!Encoded(*request.sourceImage, "the picture to change", encoded, outError)) return false;
                references.push_back(encoded);
                break;
            case ImageGenMode::Inpaint:
                if (!request.sourceImage || !request.maskImage) {
                    return Reject(outError, ErrorCode::InvalidRequest,
                                  "Inpaint needs ImageGenRequest::sourceImage and maskImage");
                }
                if (!Encoded(*request.sourceImage, "the picture to change", encoded, outError)) return false;
                body["init_image"] = encoded;
                if (!Encoded(*request.maskImage, "the mask", encoded, outError)) return false;
                body["mask_image"] = encoded;
                body["strength"]   = std::clamp(request.strength.value_or(1.0), 0.0, 1.0);
                break;
            default:
                return Reject(outError, ErrorCode::UnsupportedFormat,
                              "the picture engine makes a picture, changes one and makes a part of one anew; "
                              "it has no other mode");
        }
        for (const ControlImage& control : request.controlImages) {
            if (control.type != ControlType::Reference) {
                return Reject(outError, ErrorCode::UnsupportedFormat,
                              "the picture engine takes reference pictures, no other control type");
            }
            if (!Encoded(control.image, "a reference picture", encoded, outError)) return false;
            references.push_back(encoded);
        }
        const bool fromPictures = !references.empty() || body.contains("init_image");
        if (!references.empty()) body["ref_images"] = std::move(references);

        int32_t width = 0, height = 0;
        if (!Size(request, width, height, outError)) return false;
        work.pictures = std::max(1, request.count);
        // 31 bits: what every program shows and takes as a seed.
        work.seed = request.seed ? (*request.seed & 0x7FFFFFFFFFFFFFFFull) : (std::random_device{}() & 0x7FFFFFFFu);

        body["prompt"] = request.prompt;
        if (!request.negativePrompt.empty()) body["negative_prompt"] = request.negativePrompt;
        body["width"]         = width;
        body["height"]        = height;
        body["seed"]          = static_cast<int64_t>(work.seed);
        body["batch_count"]   = work.pictures;
        body["output_format"] = request.outputFormat == ImageFormat::Jpeg ? "jpeg" : "png";
        if (request.outputFormat == ImageFormat::Jpeg) body["output_compression"] = 92;
        const int whole = IntOption(FindOption(request.options, config_.providerOptions, "tiles_above"), kMostPixelsWhole);
        if (static_cast<int64_t>(width) * height > whole) body["vae_tiling_params"]["enabled"] = true;
        // The engine's own note holds the prompt and this computer's paths.
        body["embed_image_metadata"] = false;

        json sampling = json::object();
        if (request.steps) sampling["sample_steps"] = std::clamp(*request.steps, 1, 100);
        if (request.guidanceScale) sampling["guidance"]["txt_cfg"] = *request.guidanceScale;
        if (!request.scheduler.empty()) sampling["scheduler"] = request.scheduler;
        const std::string method = TextOption(FindOption(request.options, config_.providerOptions, "sample_method"));
        if (!method.empty()) sampling["sample_method"] = method;
        if (!sampling.empty()) body["sample_params"] = std::move(sampling);

        const bool preview = job && BoolOption(FindOption(request.options, config_.providerOptions, "preview"), true);
        body["preview"] = preview ? "proj" : "none";

        // A server without a key of its own needs none; a key that is named and
        // not found is an error.
        Error keyError;
        work.key = ResolveApiKey(config_, &keyError);
        if (work.key.empty() && !config_.apiKeyVaultRef.empty()) {
            if (outError) *outError = keyError;
            return false;
        }
        work.transport = transport_;
        work.baseUrl   = baseUrl_;
        work.model     = !request.model.empty() ? request.model : config_.defaultModel;
        const std::string name = TextOption(FindOption(request.options, config_.providerOptions, "model_name"));
        work.madeWith  = "UltraAI, " + (!name.empty() ? name : !work.model.empty() ? work.model
                                                                                   : std::string("stable-diffusion.cpp"));
        work.origin    = fromPictures ? AIPictureOrigin::Changed : AIPictureOrigin::Made;
        work.timeoutMs = config_.timeoutMs == ProviderConfig{}.timeoutMs ? kPictureTimeoutMs * work.pictures
                                                                         : config_.timeoutMs;
        work.pollIntervalMs =
            std::max(1, IntOption(FindOption(request.options, config_.providerOptions, "poll_interval_ms"), 500));
        // A file name or a prompt in a broken encoding must not throw.
        work.body = body.dump(-1, ' ', false, json::error_handler_t::replace);
        return true;
    }

    ImageGenConfig config_;
    std::shared_ptr<ITransport> transport_;
    std::string baseUrl_;
};

} // namespace

std::unique_ptr<IImageGen> CreateStableDiffusionCppImageGen(const ImageGenConfig& config, Error* outError,
                                                            std::shared_ptr<ITransport> transport) {
    if (outError) *outError = Error{};
    if (!transport) {
#ifdef ULTRAAI_HAS_ULTRANET
        transport = std::make_shared<UltraNetTransport>();
#else
        Reject(outError, ErrorCode::NetworkError,
               "the stable-diffusion.cpp adapter needs a transport: build with ULTRAAI_USE_ULTRANET=ON or inject one");
        return nullptr;
#endif
    }
    return std::make_unique<StableDiffusionCppImageGen>(config, std::move(transport));
}

} // namespace UltraAI

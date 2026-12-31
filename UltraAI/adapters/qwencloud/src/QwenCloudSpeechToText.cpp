// UltraAI/adapters/qwencloud/src/QwenCloudSpeechToText.cpp
// Hosted Qwen speech recognition (qwen-audio-*-asr): one recording in, its
// text out, through POST {host}/api/v1/services/aigc/multimodal-generation/
// generation.
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "UltraAIQwenCloud.h"

#include "QwenCloudInternal.h"

#include <future>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraAI {

namespace {

using namespace qwencloud_detail;

struct RecordingFormat {
    const char* name;        // the API's "format"
    const char* mime;
    const char* extension;
};

constexpr RecordingFormat kFormats[] = {
    {"mp3",  "audio/mpeg", ".mp3"},  {"wav",  "audio/wav",  ".wav"},
    {"flac", "audio/flac", ".flac"}, {"opus", "audio/opus", ".opus"},
    {"ogg",  "audio/ogg",  ".ogg"},  {"m4a",  "audio/mp4",  ".m4a"},
    {"webm", "audio/webm", ".webm"}, {"aac",  "audio/aac",  ".aac"},
    {"amr",  "audio/amr",  ".amr"},  {"mp4",  "audio/mp4",  ".mp4"},
};

const RecordingFormat* ByName(const std::string& name) {
    for (const RecordingFormat& f : kFormats) {
        if (name == f.name) return &f;
    }
    return nullptr;
}

const RecordingFormat* ByExtension(std::string path) {
    path = Lower(path.substr(0, path.find_first_of("?#")));
    for (const RecordingFormat& f : kFormats) {
        if (EndsWith(path, f.extension)) return &f;
    }
    return nullptr;
}

// What the recording is: as the caller declared it, else by its type, its
// name, its address. Null when none of them says.
const RecordingFormat* FormatOf(const TranscribeRequest& request) {
    switch (request.format.encoding) {
        case AudioEncoding::Mp3:  return ByName("mp3");
        case AudioEncoding::Wav:  return ByName("wav");
        case AudioEncoding::Flac: return ByName("flac");
        case AudioEncoding::Opus: return ByName("opus");
        case AudioEncoding::Ogg:  return ByName("ogg");
        case AudioEncoding::M4a:  return ByName("m4a");
        case AudioEncoding::Webm: return ByName("webm");
        default: break;
    }
    const std::string mime = Lower(request.audio.mimeType);
    static const struct { const char* part; const char* name; } kMimes[] = {
        {"mpeg", "mp3"}, {"mp3", "mp3"}, {"wav", "wav"}, {"flac", "flac"},
        {"opus", "opus"}, {"ogg", "ogg"}, {"m4a", "m4a"}, {"mp4", "m4a"},
        {"webm", "webm"}, {"aac", "aac"}, {"amr", "amr"},
    };
    for (const auto& m : kMimes) {
        if (mime.find(m.part) != std::string::npos) return ByName(m.name);
    }
    if (const auto* f = ByExtension(request.audio.filename)) return f;
    return ByExtension(request.audio.url);
}

class QwenCloudSpeechToText : public ISpeechToText {
public:
    QwenCloudSpeechToText(SpeechToTextConfig config,
                          std::shared_ptr<ITransport> transport)
        : config_(std::move(config)), transport_(std::move(transport)),
          host_(ServiceHost(config_.baseUrl)) {}

    STTProviderCapabilities GetCapabilities() const override {
        STTProviderCapabilities caps;
        caps.providerId = kProviderId;
        caps.supportedEncodings = {AudioEncoding::Mp3, AudioEncoding::Wav,
                                   AudioEncoding::Flac, AudioEncoding::Opus,
                                   AudioEncoding::Ogg, AudioEncoding::M4a,
                                   AudioEncoding::Webm};
        auto add = [&caps](const std::string& id, const std::string& name) {
            for (const STTModelInfo& known : caps.models) {
                if (known.id == id) return;
            }
            STTModelInfo model;
            model.id          = id;
            model.displayName = name;
            caps.models.push_back(std::move(model));
        };
        // The configured model first: a caller reads with the first one.
        if (!config_.defaultModel.empty()) {
            add(config_.defaultModel, config_.defaultModel);
        }
        add("qwen-audio-3.1-asr-flash", "Qwen Audio 3.1 ASR Flash");
        add("qwen-audio-3.0-asr-flash", "Qwen Audio 3.0 ASR Flash");
        return caps;
    }

    TranscribeResponse Transcribe(const TranscribeRequest& request) override {
        TranscribeResponse out;
        json body;
        if (!BuildBody(request, body, &out.error)) return out;

        std::string key;
        if (!key_.Resolve(config_, key, &out.error)) return out;

        json answer;
        if (!PostJson(*transport_, host_ + kGenerationPath, key,
                      config_.timeoutMs, body, answer, &out.error)) {
            return out;
        }

        // {"output":{"text":"..."},"usage":{...}}. Silence is an empty text,
        // so only a missing one is an error.
        const json output = answer.value("output", json::object());
        if (!output.is_object() || !output.contains("text") ||
            !output["text"].is_string()) {
            out.error.code    = ErrorCode::ProviderError;
            out.error.message = "the Qwen speech answer carried no text";
            return out;
        }
        out.text = output["text"].get<std::string>();

        const json usage = answer.value("usage", json::object());
        out.usage.inputTokens  = static_cast<int32_t>(Num(usage, "input_tokens"));
        out.usage.outputTokens = static_cast<int32_t>(Num(usage, "output_tokens"));
        return out;
    }

    std::future<TranscribeResponse> TranscribeAsync(
        const TranscribeRequest& request) override {
        return std::async(std::launch::async,
                          [this, request] { return Transcribe(request); });
    }

    // Live recognition is the service's WebSocket API, which this adapter
    // does not speak.
    LiveTranscriber StartLiveTranscribe(const TranscribeRequest&,
                                        TranscriptCallback onEvent) override {
        if (onEvent) {
            StreamingTranscriptEvent event;
            event.kind          = StreamingTranscriptKind::Error;
            event.error.code    = ErrorCode::UnsupportedFormat;
            event.error.message = "live transcription is not supported by the "
                                  "hosted Qwen adapter";
            onEvent(event);
        }
        return nullptr;
    }

private:
    bool BuildBody(const TranscribeRequest& request, json& body,
                   Error* outError) const {
        auto reject = [outError](ErrorCode code, const std::string& message) {
            if (outError) { outError->code = code; outError->message = message; }
            return false;
        };

        if (request.audio.bytes.empty() && request.audio.url.empty()) {
            return reject(ErrorCode::InvalidRequest,
                          "TranscribeRequest::audio has neither bytes nor a url");
        }
        if (request.translateToEnglish) {
            return reject(ErrorCode::UnsupportedFormat,
                          "Qwen speech recognition writes the language that is "
                          "spoken; translate the text afterwards");
        }
        if (request.format.encoding == AudioEncoding::PcmS16Le ||
            request.format.encoding == AudioEncoding::PcmF32Le) {
            return reject(ErrorCode::UnsupportedFormat,
                          "Qwen speech recognition takes audio files, not raw "
                          "PCM: put it in a WAV container");
        }
        const RecordingFormat* format = FormatOf(request);
        if (!format && !request.audio.bytes.empty()) {
            return reject(ErrorCode::UnsupportedFormat,
                          "the recording's format is not known: set "
                          "TranscribeRequest::format or the audio's mimeType "
                          "or filename");
        }

        json parameters = json::object();
        if (format) parameters["format"] = format->name;
        if (request.format.sampleRateHz > 0) {
            parameters["sample_rate"] = request.format.sampleRateHz;
        }
        if (!request.language.empty()) {
            parameters["language_hints"] =
                json::array({PrimaryLanguage(request.language)});
        }
        ApplyOptions(parameters, config_.providerOptions);
        ApplyOptions(parameters, request.options);

        // The type goes by the format found, not by what the caller's
        // platform calls it ("audio/x-wav").
        MediaBlob audio = request.audio;
        if (format) audio.mimeType = format->mime;
        json part;
        part["type"]                = "input_audio";
        part["input_audio"]["data"] = MediaReference(audio, "audio/mpeg");

        body["model"] = !request.model.empty()        ? request.model
                      : !config_.defaultModel.empty() ? config_.defaultModel
                                                      : kDefaultHearingModel;
        body["input"]["messages"] = json::array(
            {json{{"role", "user"}, {"content", json::array({part})}}});
        body["parameters"] = std::move(parameters);
        return true;
    }

    SpeechToTextConfig config_;
    std::shared_ptr<ITransport> transport_;
    std::string host_;
    KeyHolder key_;
};

} // namespace

std::unique_ptr<ISpeechToText> CreateQwenCloudSpeechToText(
    const SpeechToTextConfig& config,
    Error* outError,
    std::shared_ptr<ITransport> transport) {
    if (!EnsureTransport(transport, outError)) return nullptr;
    return std::make_unique<QwenCloudSpeechToText>(WithCredential(config),
                                                   std::move(transport));
}

} // namespace UltraAI

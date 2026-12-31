// UltraAI/adapters/qwencloud/src/QwenCloudTextToSpeech.cpp
// Hosted Qwen speech synthesis. The service has two endpoints with the same
// envelope ({model, input} in, output.audio out): the speech synthesizer for
// qwen-audio and cosyvoice models, and the multimodal one for qwen3-tts.
// Speak() gets an address and downloads it; SpeakStream() gets base64 pieces
// over SSE.
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "UltraAIQwenCloud.h"

#include "QwenCloudInternal.h"
#include "UltraAIStreamHandleBase.h"

#include <algorithm>
#include <cmath>
#include <future>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraAI {

namespace {

using namespace qwencloud_detail;

// The multimodal endpoint answers for the qwen3-tts models (and the older
// qwen-tts), the synthesizer for every other one.
bool IsSynthesizerModel(const std::string& model) {
    return StartsWith(model, "qwen-audio-") || !StartsWith(model, "qwen");
}

struct ModelVoices {
    const char* modelPrefix;
    std::vector<const char*> voices;   // the default voice first
};

// The voices the service documents for its models, a selection for some. It
// has no call that lists them.
const std::vector<ModelVoices>& KnownVoices() {
    static const std::vector<ModelVoices> kVoices = {
        {"qwen-audio-3.1-tts",
         {"longanhuan_v3.1", "longanlingxin_v3.1", "longanfengyue_v3.1",
          "xunanchuan_v3.1"}},
        {"qwen-audio-3.0-tts-flash",
         {"longanfengyue", "longanyuanfei", "longanlingxi", "longanxiaoxin",
          "longanhuan_v3.6", "longjielidou_v3.6", "longpaopao_v3.6",
          "longhuohuo_v3.6", "longchuanshu_v3.6", "loongmary",
          "loongeva_v3.6", "loongjohn"}},
        {"qwen-audio-3.0-tts-plus", {"longanlingxin", "longanlufeng"}},
        {"qwen3-tts", {"Cherry", "Serena", "Ethan", "Chelsie"}},
    };
    return kVoices;
}

const std::vector<const char*>* VoicesOf(const std::string& model) {
    for (const ModelVoices& entry : KnownVoices()) {
        if (StartsWith(model, entry.modelPrefix)) return &entry.voices;
    }
    return nullptr;
}

const char* FormatName(TtsAudioFormat format) {
    switch (format) {
        case TtsAudioFormat::Mp3:      return "mp3";
        case TtsAudioFormat::Wav:      return "wav";
        case TtsAudioFormat::Opus:     return "opus";
        case TtsAudioFormat::PcmS16Le: return "pcm";
        default:                       return nullptr;
    }
}

const char* FormatMime(TtsAudioFormat format) {
    switch (format) {
        case TtsAudioFormat::Mp3:      return "audio/mpeg";
        case TtsAudioFormat::Wav:      return "audio/wav";
        case TtsAudioFormat::Opus:     return "audio/opus";
        case TtsAudioFormat::PcmS16Le: return "audio/L16";
        default:                       return "application/octet-stream";
    }
}

// qwen3-tts names its languages in English. "Auto" for one it does not have.
const char* LanguageType(const std::string& tag) {
    static const struct { const char* code; const char* name; } kNames[] = {
        {"zh", "Chinese"},    {"en", "English"}, {"de", "German"},
        {"it", "Italian"},    {"pt", "Portuguese"}, {"es", "Spanish"},
        {"ja", "Japanese"},   {"ko", "Korean"},  {"fr", "French"},
        {"ru", "Russian"},
    };
    const std::string primary = PrimaryLanguage(tag);
    for (const auto& n : kNames) {
        if (primary == n.code) return n.name;
    }
    return "Auto";
}

int32_t CountUtf8Characters(const std::string& text) {
    int32_t count = 0;
    for (unsigned char c : text) {
        if ((c & 0xC0) != 0x80) ++count;   // not a continuation byte
    }
    return count;
}

// output.audio of an answer or a stream part; an empty object when absent.
json AudioOf(const json& body) {
    if (!body.is_object() || !body.contains("output") ||
        !body["output"].is_object()) {
        return json::object();
    }
    const json& output = body["output"];
    return output.contains("audio") && output["audio"].is_object()
               ? output["audio"] : json::object();
}

class QwenCloudTextToSpeech : public ITextToSpeech {
public:
    QwenCloudTextToSpeech(TextToSpeechConfig config,
                          std::shared_ptr<ITransport> transport)
        : config_(std::move(config)), transport_(std::move(transport)),
          host_(ServiceHost(config_.baseUrl)) {}

    TTSProviderCapabilities GetCapabilities() const override {
        TTSProviderCapabilities caps;
        caps.providerId = kProviderId;
        auto add = [&caps](const char* id, const char* name) {
            TTSModelInfo model;
            model.id          = id;
            model.displayName = name;
            if (IsSynthesizerModel(id)) {
                model.supportedFormats = {TtsAudioFormat::Mp3,
                                          TtsAudioFormat::Wav,
                                          TtsAudioFormat::Opus,
                                          TtsAudioFormat::PcmS16Le};
            } else {
                model.supportedFormats   = {TtsAudioFormat::Wav,
                                            TtsAudioFormat::PcmS16Le};
                model.supportedLanguages = {"zh", "en", "de", "it", "pt",
                                            "es", "ja", "ko", "fr", "ru"};
            }
            model.supportsStreaming = true;
            caps.models.push_back(std::move(model));
        };
        add("qwen-audio-3.1-tts-flash", "Qwen Audio 3.1 TTS Flash");
        add("qwen-audio-3.1-tts-plus",  "Qwen Audio 3.1 TTS Plus");
        add("qwen-audio-3.0-tts-flash", "Qwen Audio 3.0 TTS Flash");
        add("qwen-audio-3.0-tts-plus",  "Qwen Audio 3.0 TTS Plus");
        add("qwen3-tts-flash",          "Qwen3 TTS Flash");
        return caps;
    }

    std::vector<VoiceInfo> ListVoices(const std::string& language) override {
        (void)language;   // the service does not publish a voice's language
        std::vector<VoiceInfo> voices;
        if (const auto* known = VoicesOf(ModelFor({}))) {
            for (const char* id : *known) {
                VoiceInfo voice;
                voice.id          = id;
                voice.displayName = id;
                voices.push_back(std::move(voice));
            }
        }
        return voices;
    }

    SpeakResponse Speak(const SpeakRequest& request) override {
        SpeakResponse out;
        json body;
        std::string url;
        if (!BuildBody(request, /*stream=*/false, body, url, &out.error)) {
            return out;
        }
        std::string key;
        if (!key_.Resolve(config_, key, &out.error)) return out;

        json answer;
        if (!PostJson(*transport_, url, key, config_.timeoutMs, body, answer,
                      &out.error)) {
            return out;
        }
        const json audio = AudioOf(answer);
        const std::string address = Str(audio, "url");
        if (address.empty()) {
            out.error.code    = ErrorCode::ProviderError;
            out.error.message = "the Qwen speech answer carried no audio";
            return out;
        }
        TransportResponse file;
        if (!Download(*transport_, address, config_.timeoutMs, file,
                      &out.error)) {
            return out;
        }
        if (file.body.empty()) {
            out.error.code    = ErrorCode::ProviderError;
            out.error.message = "the synthesized recording is empty";
            return out;
        }
        out.audio.url = address;
        out.audio.bytes.assign(file.body.begin(), file.body.end());
        out.audio.mimeType     = FormatMime(request.format);
        out.durationSec        = Num(audio, "duration");
        out.usage.audioSeconds = out.durationSec;

        const json usage = answer.value("usage", json::object());
        out.usage.inputTokens  = static_cast<int32_t>(Num(usage, "input_tokens"));
        out.usage.outputTokens = static_cast<int32_t>(Num(usage, "output_tokens"));
        out.usage.units        = static_cast<int32_t>(Num(usage, "characters"));
        if (out.usage.units == 0) {
            out.usage.units = CountUtf8Characters(request.text);
        }
        return out;
    }

    std::future<SpeakResponse> SpeakAsync(const SpeakRequest& request) override {
        return std::async(std::launch::async,
                          [this, request] { return Speak(request); });
    }

    StreamHandle SpeakStream(const SpeakRequest& request,
                             TtsStreamCallback onEvent) override {
        auto handle = std::make_shared<StreamHandleBase>();

        Error error;
        json body;
        TransportRequest net;
        std::string key;
        if (!BuildBody(request, /*stream=*/true, body, net.url, &error) ||
            !key_.Resolve(config_, key, &error)) {
            if (onEvent) {
                TtsStreamEvent event;
                event.kind  = TtsStreamEventKind::Error;
                event.error = error;
                onEvent(event);
            }
            handle->MarkDone();
            return handle;
        }
        net.method    = "POST";
        net.timeoutMs = config_.timeoutMs;
        net.headers   = {{"content-type", "application/json"},
                         {"authorization", "Bearer " + key},
                         {"accept", "text/event-stream"},
                         {"x-dashscope-sse", "enable"}};
        net.body      = body.dump();

        struct StreamState {
            bool heard = false;
            Error error;
        };
        auto state = std::make_shared<StreamState>();

        CancelFn cancel = transport_->SseStream(
            net,
            [state, handle, onEvent](const TransportSseEvent& event) {
                if (handle->IsCancelled() || !state->error.IsOk()) return;
                const json part = ParseJsonLenient(event.data);
                if (IsFailure(part, 200, &state->error)) return;

                const std::string data = Str(AudioOf(part), "data");
                if (data.empty()) return;   // sentence marks, the last part
                bool ok = false;
                TtsStreamEvent chunk;
                chunk.kind       = TtsStreamEventKind::AudioChunk;
                chunk.audioChunk = Base64Decode(data, &ok);
                if (!ok) {
                    state->error.code    = ErrorCode::ProviderError;
                    state->error.message = "the Qwen speech stream sent audio "
                                           "that is not valid base64";
                    return;
                }
                state->heard = true;
                if (onEvent) onEvent(chunk);
            },
            [state, handle, onEvent](const Error& error, int statusCode) {
                (void)statusCode;
                Error final = !state->error.IsOk() ? state->error : error;
                if (handle->IsCancelled()) {
                    final.code    = ErrorCode::Cancelled;
                    final.message = "synthesis cancelled";
                } else if (final.IsOk() && !state->heard) {
                    final.code    = ErrorCode::ProviderError;
                    final.message = "the Qwen speech stream carried no audio";
                }
                TtsStreamEvent terminal;
                terminal.kind  = final.IsOk() ? TtsStreamEventKind::Done
                                              : TtsStreamEventKind::Error;
                terminal.error = final;
                if (onEvent) onEvent(terminal);
                handle->MarkDone();
            });
        handle->SetCancelHook([cancel] { if (cancel) cancel(); });
        return handle;
    }

    CloneVoiceResponse CloneVoice(const CloneVoiceRequest& request) override {
        (void)request;
        CloneVoiceResponse out;
        out.error.code    = ErrorCode::UnsupportedFormat;
        out.error.message = "the hosted Qwen adapter does not clone voices; "
                            "enrol the voice in Model Studio and pass its id "
                            "as SpeakRequest::voiceId";
        return out;
    }

private:
    std::string ModelFor(const std::string& requested) const {
        return !requested.empty()            ? requested
             : !config_.defaultModel.empty() ? config_.defaultModel
                                             : kDefaultSpeechModel;
    }

    bool BuildBody(const SpeakRequest& request, bool stream, json& body,
                   std::string& outUrl, Error* outError) const {
        auto reject = [outError](ErrorCode code, const std::string& message) {
            if (outError) { outError->code = code; outError->message = message; }
            return false;
        };

        if (request.text.empty()) {
            return reject(ErrorCode::InvalidRequest,
                          "SpeakRequest::text is empty");
        }
        if (request.ssml) {
            return reject(ErrorCode::UnsupportedFormat,
                          "Qwen speech synthesis takes plain text, not SSML");
        }
        const std::string model = ModelFor(request.model);
        std::string voice = request.voiceId;
        if (voice.empty()) {
            const auto* known = VoicesOf(model);
            if (!known) {
                return reject(ErrorCode::InvalidRequest,
                              "SpeakRequest::voiceId is required: no voice of " +
                              model + " is known here");
            }
            voice = known->front();
        }

        json input;
        input["text"]  = request.text;
        input["voice"] = voice;
        if (IsSynthesizerModel(model)) {
            const char* format = FormatName(request.format);
            if (!format) {
                return reject(ErrorCode::UnsupportedFormat,
                              model + " answers in mp3, wav, opus and 16-bit "
                              "PCM");
            }
            input["format"] = format;
            if (request.sampleRateHz > 0) {
                input["sample_rate"] = request.sampleRateHz;
            }
            // Only what differs from the service's own voice is sent.
            if (request.speed != 1.0) {
                input["rate"] = std::clamp(request.speed, 0.5, 2.0);
            }
            if (request.pitch != 0.0) {
                input["pitch"] =
                    std::clamp(std::exp2(request.pitch / 12.0), 0.5, 2.0);
            }
            if (request.volume != 1.0) {
                // 0 .. 100, where 50 is the service's own loudness.
                input["volume"] = static_cast<int>(
                    std::lround(std::clamp(request.volume, 0.0, 2.0) * 50.0));
            }
            if (!request.style.empty()) input["instruction"] = request.style;
            if (!request.language.empty()) {
                input["language_hints"] =
                    json::array({PrimaryLanguage(request.language)});
            }
            outUrl = host_ + kSynthesizerPath;
        } else {
            const TtsAudioFormat only =
                stream ? TtsAudioFormat::PcmS16Le : TtsAudioFormat::Wav;
            if (request.format != only) {
                return reject(ErrorCode::UnsupportedFormat,
                              model + (stream ? " streams 16-bit PCM only"
                                              : " answers in wav only"));
            }
            input["language_type"] = LanguageType(request.language);
            outUrl = host_ + kGenerationPath;
        }
        ApplyOptions(input, config_.providerOptions);
        ApplyOptions(input, request.options);

        body["model"] = model;
        body["input"] = std::move(input);
        return true;
    }

    TextToSpeechConfig config_;
    std::shared_ptr<ITransport> transport_;
    std::string host_;
    KeyHolder key_;
};

} // namespace

std::unique_ptr<ITextToSpeech> CreateQwenCloudTextToSpeech(
    const TextToSpeechConfig& config,
    Error* outError,
    std::shared_ptr<ITransport> transport) {
    if (!EnsureTransport(transport, outError)) return nullptr;
    return std::make_unique<QwenCloudTextToSpeech>(WithCredential(config),
                                                   std::move(transport));
}

} // namespace UltraAI

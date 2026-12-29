// UltraAI/adapters/moonshine/src/MoonshineTextToSpeech.cpp
// ITextToSpeech on Moonshine Voice's C API (moonshine-c-api.h): one
// synthesizer per (language, voice), kept for the adapter's lifetime, and
// the float samples it returns packed as WAV or raw PCM.
// Version: 0.1.1 - marks the owner's use of AI (UltraAIOwnUse.h)
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module

#include "UltraAIMoonshine.h"

#include "UltraAIOwnUse.h"
#include "UltraAIStreamHandleBase.h"
#include "../../../../UltraCanvas/include/UltraCanvasPathUtf8.h"

#include "moonshine-c-api.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <thread>
#include <variant>

namespace UltraAI {

namespace {

namespace fs = std::filesystem;

Error MakeError(ErrorCode code, std::string message) {
    Error e;
    e.code = code;
    e.message = std::move(message);
    return e;
}

void SetError(Error* out, ErrorCode code, std::string message) {
    if (out) *out = MakeError(code, std::move(message));
}

std::string LibraryError(int32_t rc) {
    const char* text = moonshine_error_to_string(rc);
    return text ? std::string(text) : ("error " + std::to_string(rc));
}

// The values of every `"key":"value"` pair in a JSON text the library
// wrote. Its strings here are file names, URLs and voice ids: a backslash
// escape is taken literally (\/ and \" are the only ones that can occur).
std::vector<std::string> JsonStringValues(const std::string& json, const std::string& key) {
    std::vector<std::string> out;
    const std::string needle = "\"" + key + "\"";
    size_t at = 0;
    while ((at = json.find(needle, at)) != std::string::npos) {
        at += needle.size();
        size_t i = at;
        while (i < json.size() && (json[i] == ' ' || json[i] == ':')) ++i;
        if (i >= json.size() || json[i] != '"') continue;
        std::string value;
        for (++i; i < json.size() && json[i] != '"'; ++i) {
            if (json[i] == '\\' && i + 1 < json.size()) ++i;
            value.push_back(json[i]);
        }
        out.push_back(std::move(value));
        at = i;
    }
    return out;
}

// moonshine_option_t over strings this object keeps alive.
class Options {
public:
    void Add(const std::string& name, const std::string& value) {
        strings_.push_back(name);
        strings_.push_back(value);
    }
    const moonshine_option_t* Data() {
        list_.clear();
        for (size_t i = 0; i + 1 < strings_.size(); i += 2) {
            list_.push_back({strings_[i].c_str(), strings_[i + 1].c_str()});
        }
        return list_.empty() ? nullptr : list_.data();
    }
    uint64_t Count() const { return strings_.size() / 2; }
private:
    std::vector<std::string> strings_;   // name, value, name, value ...
    std::vector<moonshine_option_t> list_;
};

bool StartsWith(const std::string& s, const char* prefix) {
    return s.rfind(prefix, 0) == 0;
}

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// A file name from the library, safe to create under the asset root: a
// relative path of plain segments.
bool IsSafeRelativeName(const std::string& name) {
    if (name.empty() || name.front() == '/' || name.find('\\') != std::string::npos ||
        name.find(':') != std::string::npos) {
        return false;
    }
    size_t start = 0;
    while (start <= name.size()) {
        const size_t end = std::min(name.find('/', start), name.size());
        const std::string segment = name.substr(start, end - start);
        if (segment.empty() || segment == "." || segment == "..") return false;
        for (unsigned char c : segment) {
            if (c < 0x20) return false;
        }
        start = end + 1;
    }
    return true;
}

void AppendLe(std::vector<uint8_t>& out, uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) out.push_back(static_cast<uint8_t>((value >> (8 * i)) & 0xff));
}

std::vector<uint8_t> PackS16(const float* samples, size_t count, double volume) {
    std::vector<uint8_t> out;
    out.reserve(count * 2);
    for (size_t i = 0; i < count; ++i) {
        const double v = std::clamp(static_cast<double>(samples[i]) * volume, -1.0, 1.0);
        const int16_t s = static_cast<int16_t>(std::lround(v * 32767.0));
        out.push_back(static_cast<uint8_t>(s & 0xff));
        out.push_back(static_cast<uint8_t>((s >> 8) & 0xff));
    }
    return out;
}

std::vector<uint8_t> PackF32(const float* samples, size_t count, double volume) {
    std::vector<uint8_t> out(count * 4);
    for (size_t i = 0; i < count; ++i) {
        const float v = static_cast<float>(samples[i] * volume);
        uint32_t bits = 0;
        std::memcpy(&bits, &v, 4);
        for (int b = 0; b < 4; ++b) out[i * 4 + b] = static_cast<uint8_t>((bits >> (8 * b)) & 0xff);
    }
    return out;
}

std::vector<uint8_t> PackWav(const float* samples, size_t count, int sampleRate, double volume) {
    const std::vector<uint8_t> pcm = PackS16(samples, count, volume);
    std::vector<uint8_t> out;
    out.reserve(44 + pcm.size());
    const auto tag = [&](const char* t) { out.insert(out.end(), t, t + 4); };
    tag("RIFF"); AppendLe(out, static_cast<uint32_t>(36 + pcm.size()), 4);
    tag("WAVE"); tag("fmt "); AppendLe(out, 16, 4);
    AppendLe(out, 1, 2);                                   // PCM
    AppendLe(out, 1, 2);                                   // mono
    AppendLe(out, static_cast<uint32_t>(sampleRate), 4);
    AppendLe(out, static_cast<uint32_t>(sampleRate) * 2, 4);
    AppendLe(out, 2, 2);                                   // block align
    AppendLe(out, 16, 2);                                  // bits per sample
    tag("data"); AppendLe(out, static_cast<uint32_t>(pcm.size()), 4);
    out.insert(out.end(), pcm.begin(), pcm.end());
    return out;
}

// The library is not documented as thread-safe across handles: one call at
// a time, for every adapter instance in the process.
std::mutex& LibraryMutex() {
    static std::mutex m;
    return m;
}

std::string DependenciesJson(const std::string& language, const std::string& voice,
                             const std::string& assetRoot, Error* outError) {
    Options options;
    if (!assetRoot.empty()) options.Add("g2p_root", assetRoot);
    if (!voice.empty()) options.Add("voice", voice);
    char* json = nullptr;
    int32_t rc = 0;
    {
        std::lock_guard<std::mutex> lock(LibraryMutex());
        rc = moonshine_get_tts_dependencies(language.c_str(), options.Data(), options.Count(), &json);
    }
    if (rc != MOONSHINE_ERROR_NONE || !json) {
        SetError(outError, ErrorCode::InvalidRequest,
                 "Moonshine does not know the language \"" + language + "\"" +
                 (voice.empty() ? "" : " with the voice \"" + voice + "\"") + ": " + LibraryError(rc));
        return {};
    }
    std::string text = json;
    std::free(json);
    return text;
}

} // namespace

const std::vector<std::string>& ReviewedMoonshineVoices() {
    // de_DE-thorsten-medium: the Thorsten-Voice dataset is CC0, and the voice
    // was fine-tuned from Piper's "rdh" base, CC0 as well (its model card,
    // rhasspy/piper-voices, read 2026-12-02). thorsten-high and -low are not
    // here: they were fine-tuned from the lessac and Ryan English voices,
    // whose terms were not read.
    static const std::vector<std::string> voices = {
        "piper_de_DE-thorsten-medium",
    };
    return voices;
}

bool IsReviewedMoonshineVoice(const std::string& voice) {
    if (StartsWith(voice, "kokoro_")) return true;
    const auto& reviewed = ReviewedMoonshineVoices();
    return std::find(reviewed.begin(), reviewed.end(), voice) != reviewed.end();
}

std::string DefaultMoonshineVoice(const std::string& language) {
    const std::string tag = Lower(language);
    if (tag == "de" || StartsWith(tag, "de-") || StartsWith(tag, "de_")) {
        return "piper_de_DE-thorsten-medium";
    }
    return {};
}

std::vector<MoonshineVoiceFile> MoonshineVoiceFiles(
    const std::string& language, const std::string& voice,
    const std::string& assetRoot, Error* outError) {
    std::vector<MoonshineVoiceFile> files;
    const std::string json = DependenciesJson(language, voice, assetRoot, outError);
    if (json.empty()) return files;
    const std::vector<std::string> names = JsonStringValues(json, "name");
    const std::vector<std::string> urls = JsonStringValues(json, "url");
    if (names.empty() || names.size() != urls.size()) {
        SetError(outError, ErrorCode::ProviderError,
                 "Moonshine listed no files for the language \"" + language + "\"");
        return files;
    }
    for (size_t i = 0; i < names.size(); ++i) {
        if (!IsSafeRelativeName(names[i])) {
            SetError(outError, ErrorCode::ProviderError,
                     "Moonshine named a file outside the asset folder: " + names[i]);
            return {};
        }
        MoonshineVoiceFile f;
        f.name = names[i];
        f.url = urls[i];
        if (!assetRoot.empty()) {
            std::error_code ec;
            const fs::path path = UltraCanvas::PathFromUtf8(assetRoot) / UltraCanvas::PathFromUtf8(f.name);
            f.present = fs::is_regular_file(path, ec) && fs::file_size(path, ec) > 0;
        }
        files.push_back(std::move(f));
    }
    return files;
}

bool InstallMoonshineVoice(
    const std::string& language, const std::string& voice,
    const std::string& assetRoot, ITransport& transport,
    const std::string& baseUrl,
    std::function<bool(size_t, size_t, const std::string&)> onProgress,
    Error* outError) {
    if (assetRoot.empty()) {
        SetError(outError, ErrorCode::InvalidRequest, "No asset folder was given for the Moonshine voice");
        return false;
    }
    Error listError;
    const std::vector<MoonshineVoiceFile> files = MoonshineVoiceFiles(language, voice, assetRoot, &listError);
    if (files.empty()) {
        if (outError) *outError = listError;
        return false;
    }
    std::vector<const MoonshineVoiceFile*> missing;
    for (const auto& f : files) {
        if (!f.present) missing.push_back(&f);
    }
    for (size_t i = 0; i < missing.size(); ++i) {
        const MoonshineVoiceFile& f = *missing[i];
        if (onProgress && !onProgress(i, missing.size(), f.name)) {
            SetError(outError, ErrorCode::Cancelled, "The download of the Moonshine voice was stopped");
            return false;
        }
        TransportRequest request;
        request.method = "GET";
        request.url = baseUrl.empty() ? f.url : baseUrl + f.name;
        request.timeoutMs = 600000;
        if (!StartsWith(request.url, "https://")) {
            SetError(outError, ErrorCode::InvalidRequest, "A Moonshine voice is fetched over https only: " + request.url);
            return false;
        }
        Error transportError;
        const TransportResponse response = transport.Request(request, &transportError);
        if (!transportError.IsOk()) {
            if (outError) *outError = transportError;
            return false;
        }
        if (response.statusCode != 200 || response.body.empty()) {
            SetError(outError, ErrorCode::NetworkError,
                     "Fetching " + request.url + " answered " + std::to_string(response.statusCode));
            return false;
        }
        const fs::path target = UltraCanvas::PathFromUtf8(assetRoot) / UltraCanvas::PathFromUtf8(f.name);
        fs::path part = target;
        part += ".part";
        std::error_code ec;
        fs::create_directories(target.parent_path(), ec);
        {
            std::ofstream out(part, std::ios::binary | std::ios::trunc);
            out.write(response.body.data(), static_cast<std::streamsize>(response.body.size()));
            if (!out) {
                SetError(outError, ErrorCode::ProviderError,
                         "Could not write " + UltraCanvas::PathToUtf8(part));
                return false;
            }
        }
        fs::rename(part, target, ec);
        if (ec) {
            SetError(outError, ErrorCode::ProviderError,
                     "Could not write " + UltraCanvas::PathToUtf8(target) + ": " + ec.message());
            return false;
        }
    }
    if (onProgress) onProgress(missing.size(), missing.size(), "");
    return true;
}

namespace {

class MoonshineTextToSpeech : public ITextToSpeech {
public:
    explicit MoonshineTextToSpeech(const TextToSpeechConfig& config) {
        const auto option = [&](const char* key) -> std::string {
            const auto it = config.providerOptions.find(key);
            if (it == config.providerOptions.end()) return {};
            if (const std::string* s = std::get_if<std::string>(&it->second)) return *s;
            if (const bool* b = std::get_if<bool>(&it->second)) return *b ? "true" : "false";
            return {};
        };
        assetRoot_ = option("assetRoot");
        language_ = option("language");
        if (language_.empty()) language_ = "en-us";
        voice_ = option("voice");
        allowUnreviewed_ = option("allowUnreviewedVoices") == "true";
    }

    ~MoonshineTextToSpeech() override {
        {
            std::lock_guard<std::mutex> lock(workersMutex_);
            for (auto& t : workers_) {
                if (t.joinable()) t.join();
            }
        }
        std::lock_guard<std::mutex> lock(LibraryMutex());
        for (const auto& entry : synthesizers_) moonshine_free_tts_synthesizer(entry.second);
    }

    TTSProviderCapabilities GetCapabilities() const override {
        TTSProviderCapabilities caps;
        caps.providerId = "moonshine";
        TTSModelInfo m;
        m.id = "moonshine-voice";
        m.displayName = "Moonshine Voice";
        m.supportedLanguages = {"ar-msa", "de-de", "en-gb", "en-us", "es-ar", "es-es", "es-mx",
                                "fr-fr", "hi-in", "it-it", "ja-jp", "ko-kr", "nl-nl", "pt-br",
                                "pt-pt", "ru-ru", "tr-tr", "uk-ua", "vi-vn", "zh-hans"};
        m.supportedFormats = {TtsAudioFormat::Wav, TtsAudioFormat::PcmS16Le, TtsAudioFormat::PcmF32Le};
        m.supportsSsml = false;
        m.supportsStreaming = true;
        m.supportsVoiceCloning = false;
        m.runsLocally = true;
        caps.models.push_back(std::move(m));
        return caps;
    }

    // The voices that may be spoken (reviewed, or all with
    // allowUnreviewedVoices) for `language`, or for the adapter's language.
    // styles carries "installed" for a voice whose files are under the
    // asset root.
    std::vector<VoiceInfo> ListVoices(const std::string& language) override {
        const std::string lang = language.empty() ? language_ : language;
        Options options;
        if (!assetRoot_.empty()) options.Add("g2p_root", assetRoot_);
        char* json = nullptr;
        int32_t rc = 0;
        {
            std::lock_guard<std::mutex> lock(LibraryMutex());
            rc = moonshine_get_tts_voices(lang.c_str(), options.Data(), options.Count(), &json);
        }
        std::vector<VoiceInfo> voices;
        if (rc != MOONSHINE_ERROR_NONE || !json) return voices;
        const std::string text = json;
        std::free(json);
        const std::vector<std::string> ids = JsonStringValues(text, "id");
        const std::vector<std::string> states = JsonStringValues(text, "state");
        for (size_t i = 0; i < ids.size(); ++i) {
            if (!allowUnreviewed_ && !IsReviewedMoonshineVoice(ids[i])) continue;
            VoiceInfo v;
            v.id = ids[i];
            v.displayName = ids[i].substr(ids[i].find('_') + 1);
            v.language = lang;
            v.runsLocally = true;
            if (i < states.size() && states[i] == "found") v.styles.push_back("installed");
            voices.push_back(std::move(v));
        }
        return voices;
    }

    SpeakResponse Speak(const SpeakRequest& request) override {
        SpeakResponse response;
        if (request.text.empty()) {
            response.error = MakeError(ErrorCode::InvalidRequest, "There is no text to speak");
            return response;
        }
        if (request.ssml) {
            response.error = MakeError(ErrorCode::UnsupportedFormat, "Moonshine reads plain text, not SSML");
            return response;
        }
        if (request.format != TtsAudioFormat::Wav && request.format != TtsAudioFormat::PcmS16Le &&
            request.format != TtsAudioFormat::PcmF32Le) {
            response.error = MakeError(ErrorCode::UnsupportedFormat,
                                       "Moonshine writes WAV or raw PCM (set SpeakRequest::format)");
            return response;
        }
        const std::string language = request.language.empty() ? language_ : request.language;
        std::string voice = !request.voiceId.empty() ? request.voiceId : voice_;
        if (voice.empty()) voice = DefaultMoonshineVoice(language);

        const std::shared_ptr<void> use = OwnUse::Begin();
        int32_t handle = -1;
        response.error = Synthesizer(language, voice, handle);
        if (!response.error.IsOk()) return response;

        Options options;
        if (request.speed > 0.0 && std::fabs(request.speed - 1.0) > 1e-6) {
            // Written from integers: a point as the decimal separator in
            // every locale (std::to_string follows LC_NUMERIC).
            const long thousandths = std::lround(std::clamp(request.speed, 0.1, 10.0) * 1000.0);
            std::string fraction = std::to_string(thousandths % 1000);
            fraction.insert(0, 3 - fraction.size(), '0');
            options.Add("speed", std::to_string(thousandths / 1000) + "." + fraction);
        }
        float* samples = nullptr;
        uint64_t count = 0;
        int32_t sampleRate = 0;
        int32_t rc = 0;
        {
            std::lock_guard<std::mutex> lock(LibraryMutex());
            rc = moonshine_text_to_speech(handle, request.text.c_str(), options.Data(), options.Count(),
                                          &samples, &count, &sampleRate);
        }
        if (rc != MOONSHINE_ERROR_NONE || !samples || count == 0 || sampleRate <= 0) {
            if (samples) moonshine_free_buffer(samples);
            response.error = MakeError(ErrorCode::ProviderError, "Moonshine could not speak the text: " + LibraryError(rc));
            return response;
        }
        const double volume = std::clamp(request.volume, 0.0, 1.0);
        switch (request.format) {
            case TtsAudioFormat::PcmS16Le:
                response.audio.bytes = PackS16(samples, count, volume);
                response.audio.mimeType = "audio/L16;rate=" + std::to_string(sampleRate) + ";channels=1";
                break;
            case TtsAudioFormat::PcmF32Le:
                response.audio.bytes = PackF32(samples, count, volume);
                response.audio.mimeType = "audio/pcm;format=f32le;rate=" + std::to_string(sampleRate) + ";channels=1";
                break;
            default:
                response.audio.bytes = PackWav(samples, count, sampleRate, volume);
                response.audio.mimeType = "audio/wav";
                response.audio.filename = "speech.wav";
                break;
        }
        moonshine_free_buffer(samples);
        response.durationSec = static_cast<double>(count) / sampleRate;
        response.usage.units = static_cast<int32_t>(request.text.size());
        response.usage.audioSeconds = response.durationSec;
        return response;
    }

    std::future<SpeakResponse> SpeakAsync(const SpeakRequest& request) override {
        return std::async(std::launch::async, [this, request] { return Speak(request); });
    }

    // The whole utterance is synthesized, then delivered as one AudioChunk
    // and Done: Moonshine's Piper and Kokoro voices take a fraction of the
    // audio's length, so there is little to gain from cutting it up.
    StreamHandle SpeakStream(const SpeakRequest& request, TtsStreamCallback onEvent) override {
        auto handle = std::make_shared<StreamHandleBase>();
        std::thread worker([this, request, onEvent, handle] {
            TtsStreamEvent event;
            if (handle->IsCancelled()) {
                event.kind = TtsStreamEventKind::Error;
                event.error = MakeError(ErrorCode::Cancelled, "Cancelled");
            } else {
                SpeakResponse spoken = Speak(request);
                if (!spoken.error.IsOk()) {
                    event.kind = TtsStreamEventKind::Error;
                    event.error = spoken.error;
                } else if (handle->IsCancelled()) {
                    event.kind = TtsStreamEventKind::Error;
                    event.error = MakeError(ErrorCode::Cancelled, "Cancelled");
                } else {
                    TtsStreamEvent chunk;
                    chunk.kind = TtsStreamEventKind::AudioChunk;
                    chunk.audioChunk = std::move(spoken.audio.bytes);
                    if (onEvent) onEvent(chunk);
                    event.kind = TtsStreamEventKind::Done;
                    event.timestampSec = spoken.durationSec;
                }
            }
            if (onEvent) onEvent(event);
            handle->MarkDone();
        });
        std::lock_guard<std::mutex> lock(workersMutex_);
        workers_.push_back(std::move(worker));
        return handle;
    }

    CloneVoiceResponse CloneVoice(const CloneVoiceRequest&) override {
        CloneVoiceResponse response;
        response.error = MakeError(ErrorCode::UnsupportedFormat, "The Moonshine adapter does not clone voices");
        return response;
    }

private:
    // The synthesizer for (language, voice), created on first use.
    Error Synthesizer(const std::string& language, const std::string& voice, int32_t& outHandle) {
        if (assetRoot_.empty()) {
            return MakeError(ErrorCode::InvalidRequest,
                             "The Moonshine adapter needs providerOptions[\"assetRoot\"]: the folder its voice files are in");
        }
        const std::string key = language + "\n" + voice;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            const auto it = synthesizers_.find(key);
            if (it != synthesizers_.end()) {
                outHandle = it->second;
                return {};
            }
        }
        Error listError;
        const std::vector<MoonshineVoiceFile> files = MoonshineVoiceFiles(language, voice, assetRoot_, &listError);
        if (files.empty()) return listError;

        // The licence gate: a named Piper voice outside the reviewed list,
        // or a language whose own default is a Piper voice.
        bool usesPiper = false;
        for (const auto& f : files) {
            if (f.name.find("piper-voices/") != std::string::npos) usesPiper = true;
        }
        if (!allowUnreviewed_ && usesPiper && !IsReviewedMoonshineVoice(voice)) {
            return MakeError(ErrorCode::InvalidRequest,
                             (voice.empty() ? "The language \"" + language + "\" speaks with a Piper voice"
                                            : "The voice \"" + voice + "\"") +
                             " whose licence was not reviewed for commercial use; set "
                             "providerOptions[\"allowUnreviewedVoices\"] to \"true\" to use it");
        }
        std::string missing;
        size_t missingCount = 0;
        for (const auto& f : files) {
            if (f.present) continue;
            if (missingCount++ < 3) missing += (missing.empty() ? "" : ", ") + f.name;
        }
        if (missingCount > 0) {
            return MakeError(ErrorCode::ModelNotFound,
                             "The voice is not installed: " + std::to_string(missingCount) + " file(s) missing under " +
                             assetRoot_ + " (" + missing + (missingCount > 3 ? ", ..." : "") +
                             "). InstallMoonshineVoice() fetches them.");
        }

        Options options;
        options.Add("g2p_root", assetRoot_);
        if (!voice.empty()) options.Add("voice", voice);
        int32_t handle = 0;
        {
            std::lock_guard<std::mutex> lock(LibraryMutex());
            handle = moonshine_create_tts_synthesizer_from_files(language.c_str(), nullptr, 0, options.Data(),
                                                                 options.Count(), MOONSHINE_HEADER_VERSION);
        }
        if (handle < 0) {
            return MakeError(ErrorCode::ProviderError,
                             "Moonshine could not load the voice" + (voice.empty() ? std::string() : " \"" + voice + "\"") +
                             " for \"" + language + "\": " + LibraryError(handle));
        }
        std::lock_guard<std::mutex> lock(mutex_);
        const auto inserted = synthesizers_.emplace(key, handle);
        if (!inserted.second) {
            // Another thread loaded it meanwhile.
            std::lock_guard<std::mutex> library(LibraryMutex());
            moonshine_free_tts_synthesizer(handle);
        }
        outHandle = inserted.first->second;
        return {};
    }

    std::string assetRoot_;
    std::string language_;
    std::string voice_;
    bool allowUnreviewed_ = false;
    std::mutex mutex_;
    std::map<std::string, int32_t> synthesizers_;
    std::mutex workersMutex_;
    std::vector<std::thread> workers_;
};

} // namespace

std::unique_ptr<ITextToSpeech> CreateMoonshineTextToSpeech(const TextToSpeechConfig& config, Error* outError) {
    if (outError) *outError = {};
    return std::make_unique<MoonshineTextToSpeech>(config);
}

} // namespace UltraAI

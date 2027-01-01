// libspecific/Audio/AudioBackendMiniaudio.cpp
// IAudioBackend implementation backed by miniaudio (single-header, MIT).
// Provides device enumeration, playback and capture streams, plus WAV
// encode and WAV/MP3/FLAC decode (miniaudio's built-in support). Formats
// beyond that are delegated to AudioCodecsExtra: FLAC/OGG/Opus/MP3 encode
// and OGG/Opus decode via the optional system codec libraries.
// Only compiled when ULTRACANVAS_ENABLE_AUDIO is ON.
//
// iOS: compiled as Objective-C++ there (UltraCanvas/CMakeLists.txt), as
// miniaudio's Core Audio backend requires on iOS (it talks to AVAudioSession).
// miniaudio is told to leave the audio session alone: each stream takes it
// through OS/iOS/UltraCanvasiOSAudioSession, which sets the category the open
// streams need and deactivates it after the last one, so an app does not stop
// the user's music by merely starting. The microphone permission is iOS's.
// Version: 0.6.0 - an input stream of what the computer plays (AudioStreamConfig::systemOutput): WASAPI's
//                  loopback, the default output's monitor source on PulseAudio and PipeWire
// Last Modified: 2027-01-01
// Version: 0.5.0 - a stream opens the device its deviceId names (it was read by nobody: every stream opened
//                  the system's default); a device's id is what the system's sound API calls it, the same
//                  after a restart or another device plugged in (it was the place in the list)
// Last Modified: 2026-12-27
// Version: 0.4.0 - MP3 decoded as it comes in (OpenStreamDecoder)
// Last Modified: 2026-12-26
// Version: 0.3.0 - iOS: the audio session per stream, iOS's microphone permission
// Last Modified: 2026-12-01
// Version: 0.2.0
// Author: UltraCanvas Framework

#ifdef ULTRACANVAS_ENABLE_AUDIO

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "IAudioBackend.h"
#include "AudioCodecsExtra.h"
#include "UltraCanvasUtils.h"
#if defined(ULTRACANVAS_IOS)
#include "../../OS/iOS/UltraCanvasiOSAudioSession.h"
#endif
#include <algorithm>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>

namespace UltraCanvas {

namespace {

// ===== FORMAT MAPPING =====
ma_format ToMiniaudioFormat(AudioSampleType t) {
    switch (t) {
        case AudioSampleType::PCM_S16: return ma_format_s16;
        case AudioSampleType::PCM_S24: return ma_format_s24;
        case AudioSampleType::PCM_S32: return ma_format_s32;
        case AudioSampleType::PCM_F32: return ma_format_f32;
    }
    return ma_format_s16;
}

AudioSampleType FromMiniaudioFormat(ma_format f) {
    switch (f) {
        case ma_format_s16: return AudioSampleType::PCM_S16;
        case ma_format_s24: return AudioSampleType::PCM_S24;
        case ma_format_s32: return AudioSampleType::PCM_S32;
        case ma_format_f32: return AudioSampleType::PCM_F32;
        default: return AudioSampleType::PCM_F32;
    }
}

// ===== STREAM DECODER =====
// miniaudio looks at a stream's start and goes back to it, which a stream
// from the network cannot: its first bytes are kept for that. It is told that
// there is no end to look for (tags stand there in a file).
class MiniaudioStreamDecoder : public UCAudioStreamDecoder {
public:
    explicit MiniaudioStreamDecoder(ReadBytes source) : read(std::move(source)) {}
    ~MiniaudioStreamDecoder() override {
        if (opened) ma_decoder_uninit(&decoder);
    }
    MiniaudioStreamDecoder(const MiniaudioStreamDecoder&) = delete;
    MiniaudioStreamDecoder& operator=(const MiniaudioStreamDecoder&) = delete;

    bool Init(int sampleRate, int channels) {
        ma_decoder_config config = ma_decoder_config_init(ma_format_f32, static_cast<ma_uint32>(channels),
                                                          static_cast<ma_uint32>(sampleRate));
        config.encodingFormat = ma_encoding_format_mp3;
        opened = ma_decoder_init(&OnRead, &OnSeek, this, &config, &decoder) == MA_SUCCESS;
        opening = false;
        return opened;
    }

    size_t ReadFrames(float* out, size_t frames) override {
        ma_uint64 done = 0;
        ma_decoder_read_pcm_frames(&decoder, out, frames, &done);
        return static_cast<size_t>(done);
    }

private:
    // As many bytes as there are, but not one at a time: the decoder looks
    // for a whole frame after every read.
    static constexpr size_t kAtOnce = 2048;

    size_t Read(uint8_t* out, size_t wanted) {
        size_t got = 0;
        if (at < head.size()) {
            got = std::min(wanted, head.size() - at);
            std::memcpy(out, head.data() + at, got);
            at += got;
        } else if (!opening) {
            std::vector<uint8_t>().swap(head);   // nothing goes back any more
            at = 0;
        }
        while (got < std::min(wanted, kAtOnce)) {
            const size_t more = read(out + got, wanted - got);
            if (more == 0) break;
            if (opening) {
                head.insert(head.end(), out + got, out + got + more);
                at = head.size();
            }
            got += more;
        }
        return got;
    }

    static ma_result OnRead(ma_decoder* decoder, void* out, size_t wanted, size_t* got) {
        *got = static_cast<MiniaudioStreamDecoder*>(decoder->pUserData)->Read(static_cast<uint8_t*>(out), wanted);
        return *got > 0 ? MA_SUCCESS : MA_AT_END;
    }

    static ma_result OnSeek(ma_decoder* decoder, ma_int64 offset, ma_seek_origin origin) {
        auto* self = static_cast<MiniaudioStreamDecoder*>(decoder->pUserData);
        if (origin == ma_seek_origin_start && self->opening && offset >= 0 &&
            static_cast<ma_uint64>(offset) <= self->head.size()) {
            self->at = static_cast<size_t>(offset);
            return MA_SUCCESS;
        }
        if (origin != ma_seek_origin_current || offset < 0) return MA_BAD_SEEK;
        uint8_t over[1024];   // past the tag before the first sound
        while (offset > 0) {
            const size_t got = self->Read(over, static_cast<size_t>(std::min<ma_int64>(offset, sizeof(over))));
            if (got == 0) return MA_AT_END;
            offset -= static_cast<ma_int64>(got);
        }
        return MA_SUCCESS;
    }

    ReadBytes read;
    std::vector<uint8_t> head;   // what was read while opening
    size_t at = 0;               // where in it the next read starts
    bool opening = true;
    bool opened = false;
    ma_decoder decoder{};
};

// ===== DEVICE IDS =====
// A device's id as the framework hands it out: "in:" or "out:", then the
// name the system's own sound API knows the device by (a PulseAudio source
// or sink, a WASAPI endpoint, a Core Audio UID, an ALSA device) - so the
// same device has the same id after a restart, and whatever else is plugged
// in meanwhile. A number where the API has nothing better.
std::string DeviceKey(ma_backend backend, const ma_device_id& id, bool input) {
    // A fixed char array that may not be terminated.
    auto text = [](const char* chars, size_t size) {
        size_t length = 0;
        while (length < size && chars[length] != '\0') ++length;
        return std::string(chars, length);
    };
    std::string key;
    switch (backend) {
        case ma_backend_wasapi:
            // An endpoint id is ASCII ("{0.0.1.00000000}.{...}"); anything else is written out.
            for (size_t i = 0; i < 64 && id.wasapi[i] != 0; ++i) {
                const unsigned unit = static_cast<unsigned>(id.wasapi[i]);
                if (unit >= 0x20 && unit < 0x7F) {
                    key += static_cast<char>(unit);
                } else {
                    static const char* digits = "0123456789abcdef";
                    key += "\\u";
                    for (int shift = 12; shift >= 0; shift -= 4) key += digits[(unit >> shift) & 0xF];
                }
            }
            break;
        case ma_backend_dsound: {
            static const char* digits = "0123456789abcdef";
            for (ma_uint8 byte : id.dsound) {
                key += digits[byte >> 4];
                key += digits[byte & 0xF];
            }
            break;
        }
        case ma_backend_winmm:      key = std::to_string(id.winmm); break;
        case ma_backend_coreaudio:  key = text(id.coreaudio, sizeof(id.coreaudio)); break;
        case ma_backend_sndio:      key = text(id.sndio, sizeof(id.sndio)); break;
        case ma_backend_audio4:     key = text(id.audio4, sizeof(id.audio4)); break;
        case ma_backend_oss:        key = text(id.oss, sizeof(id.oss)); break;
        case ma_backend_pulseaudio: key = text(id.pulse, sizeof(id.pulse)); break;
        case ma_backend_alsa:       key = text(id.alsa, sizeof(id.alsa)); break;
        case ma_backend_jack:       key = std::to_string(id.jack); break;
        case ma_backend_aaudio:     key = std::to_string(id.aaudio); break;
        case ma_backend_opensl:     key = std::to_string(id.opensl); break;
        case ma_backend_webaudio:   key = text(id.webaudio, sizeof(id.webaudio)); break;
        case ma_backend_custom:     key = std::to_string(id.custom.i); break;
        case ma_backend_null:       key = std::to_string(id.nullbackend); break;
    }
    return (input ? "in:" : "out:") + key;
}

// ===== STREAM =====
class MiniaudioStream : public IAudioStream {
public:
    MiniaudioStream(AudioStreamConfig cfg, AudioStreamDirection dir)
        : config(std::move(cfg)), direction(dir) {}

    ~MiniaudioStream() override {
        if (initialized) {
            ma_device_uninit(&device);
            initialized = false;
        }
        ReleaseSession();
    }

    // `chosen`: the device to open; nullptr for the system's default.
    bool Init(ma_context* ctx, const ma_device_id* chosen = nullptr) {
        if (chosen) {
            deviceId = *chosen;
            hasDeviceId = true;
        }
#if defined(ULTRACANVAS_IOS)
        // The session first: Core Audio opens the device in the category
        // that is active, and a capture device needs PlayAndRecord.
        sessionUse = direction == AudioStreamDirection::Output ? iOSAudioUse::Playback
                                                               : iOSAudioUse::Recording;
        if (!iOSAudioSessionAcquire(sessionUse)) {
            if (errorCallback) errorCallback("the iOS audio session could not be activated");
            return false;
        }
        holdsSession = true;
#endif
        ma_device_type type = direction == AudioStreamDirection::Output ? ma_device_type_playback
                                                                        : ma_device_type_capture;
        if (config.systemOutput && direction == AudioStreamDirection::Input) {
            // WASAPI listens to an output itself; with PulseAudio every
            // output has a source that carries what it plays, and the
            // server knows the default one's by this name.
            if (ctx->backend == ma_backend_wasapi) {
                type = ma_device_type_loopback;
            } else if (ctx->backend == ma_backend_pulseaudio) {
                static constexpr char kMonitor[] = "@DEFAULT_MONITOR@";
                static_assert(sizeof(kMonitor) <= sizeof(deviceId.pulse));
                std::memcpy(deviceId.pulse, kMonitor, sizeof(kMonitor));
                hasDeviceId = true;
            } else {
                return false;
            }
        }
        ma_device_config dc = ma_device_config_init(type);

        if (direction == AudioStreamDirection::Output) {
            dc.playback.format = ToMiniaudioFormat(config.sampleType);
            dc.playback.channels = config.channels;
            if (hasDeviceId) dc.playback.pDeviceID = &deviceId;
        } else {
            dc.capture.format = ToMiniaudioFormat(config.sampleType);
            dc.capture.channels = config.channels;
            if (hasDeviceId) dc.capture.pDeviceID = &deviceId;
        }
        dc.sampleRate = config.sampleRate;
        dc.dataCallback = &MiniaudioStream::OnData;
        dc.pUserData = this;
        if (config.bufferFrames > 0) {
            dc.periodSizeInFrames = static_cast<ma_uint32>(config.bufferFrames);
        }

        if (ma_device_init(ctx, &dc, &device) != MA_SUCCESS) {
            if (errorCallback) errorCallback("ma_device_init failed");
            ReleaseSession();
            return false;
        }
        initialized = true;
        return true;
    }

    bool Start() override {
        if (!initialized) return false;
        if (ma_device_start(&device) != MA_SUCCESS) {
            if (errorCallback) errorCallback("ma_device_start failed");
            return false;
        }
        running = true;
        return true;
    }

    bool Stop() override {
        if (!initialized) return true;
        ma_device_stop(&device);
        running = false;
        return true;
    }

    bool IsRunning() const override { return running; }

    void SetVolume(float v) override {
        volume = v;
        if (initialized) ma_device_set_master_volume(&device, v);
    }
    float GetVolume() const override { return volume; }

    const AudioStreamConfig& GetConfig() const override { return config; }
    AudioStreamDirection GetDirection() const override { return direction; }

private:
    void ReleaseSession() {
#if defined(ULTRACANVAS_IOS)
        if (holdsSession) iOSAudioSessionRelease(sessionUse);
        holdsSession = false;
#endif
    }

    static void OnData(ma_device* pDevice, void* pOutput, const void* pInput,
                       ma_uint32 frameCount) {
        auto* self = static_cast<MiniaudioStream*>(pDevice->pUserData);
        if (!self) return;
        if (self->direction == AudioStreamDirection::Output) {
            if (self->fillCallback) {
                self->fillCallback(pOutput, frameCount);
            } else {
                ma_uint32 bpf = ma_get_bytes_per_frame(pDevice->playback.format,
                                                       pDevice->playback.channels);
                std::memset(pOutput, 0, bpf * frameCount);
            }
        } else {
            if (self->dataCallback) {
                self->dataCallback(pInput, frameCount);
            }
        }
    }

    AudioStreamConfig config;
    ma_device_id deviceId{};        // the device asked for, kept while the stream lives
    bool hasDeviceId = false;
    AudioStreamDirection direction;
    ma_device device{};
    bool initialized = false;
    bool running = false;
    float volume = 1.0f;
#if defined(ULTRACANVAS_IOS)
    iOSAudioUse sessionUse = iOSAudioUse::Playback;
    bool holdsSession = false;
#endif
};

// ===== BACKEND =====
class MiniaudioBackend : public IAudioBackend {
public:
    bool Initialize() override {
        std::lock_guard<std::mutex> lock(mutex);
        if (initialized) return true;
        ma_context_config contextConfig = ma_context_config_init();
#if defined(ULTRACANVAS_IOS)
        // The streams manage the session (see the top of this file):
        // miniaudio would otherwise make it PlayAndRecord and activate it
        // here, stopping other apps' audio as soon as the backend starts.
        contextConfig.coreaudio.sessionCategory = ma_ios_session_category_none;
        contextConfig.coreaudio.noAudioSessionActivate = MA_TRUE;
        contextConfig.coreaudio.noAudioSessionDeactivate = MA_TRUE;
#endif
        if (ma_context_init(nullptr, 0, &contextConfig, &context) != MA_SUCCESS) {
            return false;
        }
        initialized = true;
        return true;
    }

    void Shutdown() override {
        std::lock_guard<std::mutex> lock(mutex);
        if (!initialized) return;
        ma_context_uninit(&context);
        initialized = false;
    }

    std::string GetName() const override { return "miniaudio"; }

    std::vector<AudioDeviceInfo> ListInputDevices() override {
        return ListDevices(/*input*/ true);
    }
    std::vector<AudioDeviceInfo> ListOutputDevices() override {
        return ListDevices(/*input*/ false);
    }

    AudioDeviceInfo GetDefaultInputDevice() override {
        for (auto& d : ListInputDevices()) if (d.isDefault) return d;
        return {};
    }
    AudioDeviceInfo GetDefaultOutputDevice() override {
        for (auto& d : ListOutputDevices()) if (d.isDefault) return d;
        return {};
    }

    MicrophonePermission GetMicrophonePermission() override {
#if defined(ULTRACANVAS_IOS)
        switch (iOSMicrophonePermission()) {
            case 1:  return MicrophonePermission::Granted;
            case 2:  return MicrophonePermission::Denied;
            default: return MicrophonePermission::Undetermined;
        }
#else
        // miniaudio doesn't expose OS permission state. On Linux this is always
        // implicit; on macOS/Windows the OS prompts on first capture init.
        return MicrophonePermission::Granted;
#endif
    }

    void RequestMicrophonePermission(std::function<void(bool)> cb) override {
#if defined(ULTRACANVAS_IOS)
        // iOS's own prompt: opening a capture device without permission
        // succeeds there and records silence, so it would answer true.
        iOSRequestMicrophonePermission(std::move(cb));
#else
        // Trigger by opening + closing a transient capture device. If init
        // fails because the OS denied access, propagate false.
        AudioStreamConfig cfg;
        cfg.sampleRate = 44100;
        cfg.channels = 1;
        cfg.sampleType = AudioSampleType::PCM_S16;
        auto stream = OpenInputStream(cfg);
        bool granted = stream != nullptr;
        if (cb) cb(granted);
#endif
    }

    bool CanCaptureSystemOutput() override {
        return Initialize() &&
               (context.backend == ma_backend_wasapi || context.backend == ma_backend_pulseaudio);
    }

    std::unique_ptr<IAudioStream> OpenOutputStream(const AudioStreamConfig& cfg) override {
        return OpenStream(cfg, AudioStreamDirection::Output);
    }

    std::unique_ptr<IAudioStream> OpenInputStream(const AudioStreamConfig& cfg) override {
        return OpenStream(cfg, AudioStreamDirection::Input);
    }

    std::shared_ptr<UCAudio> DecodeFile(const std::string& path) override {
        if (!Initialize()) return nullptr;
        ma_decoder decoder;
        ma_decoder_config dcfg = ma_decoder_config_init(ma_format_f32, 0, 0);
#if defined(_WIN32) || defined(_WIN64)
        // miniaudio's narrow open goes through the ANSI CRT fopen on Windows,
        // which can't represent file names outside the system code page.
        std::wstring wpath = Utf8ToWide(path);
        if (ma_decoder_init_file_w(wpath.c_str(), &dcfg, &decoder) != MA_SUCCESS) {
            // Not a format miniaudio reads: try the optional codec libraries
            // (Ogg Vorbis / Opus).
            return AudioCodecs::TryDecode(path);
        }
#else
        if (ma_decoder_init_file(path.c_str(), &dcfg, &decoder) != MA_SUCCESS) {
            return AudioCodecs::TryDecode(path);
        }
#endif
        return DecodeViaDecoder(decoder);
    }

    std::shared_ptr<UCAudio> DecodeMemory(const uint8_t* data, size_t size) override {
        if (!Initialize() || !data || !size) return nullptr;
        ma_decoder decoder;
        ma_decoder_config dcfg = ma_decoder_config_init(ma_format_f32, 0, 0);
        if (ma_decoder_init_memory(data, size, &dcfg, &decoder) != MA_SUCCESS) {
            return nullptr;
        }
        return DecodeViaDecoder(decoder);
    }

    std::unique_ptr<UCAudioStreamDecoder> OpenStreamDecoder(UCAudioStreamDecoder::ReadBytes read, int sampleRate,
                                                            int channels) override {
        auto decoder = std::make_unique<MiniaudioStreamDecoder>(std::move(read));
        if (!decoder->Init(sampleRate, channels)) return nullptr;
        return decoder;
    }

    std::string DescribeDecodeFailure(const std::string& path) override {
        // The optional-codec layer knows what an MPEG-4 container turned out to
        // hold and which library would decode it; miniaudio itself only knows
        // that its own decoders declined.
        return AudioCodecs::DescribeDecodeFailure(path);
    }

    bool EncodeFile(const std::string& path, const UCAudio& audio,
                    AudioFormat format) override {
        if (!Initialize() || !audio.IsValid()) return false;
        ma_encoding_format enc;
        switch (format) {
            case AudioFormat::WAV: enc = ma_encoding_format_wav; break;
            default:
                // Only WAV is built into miniaudio; everything else goes to
                // the optional codec libraries (FLAC/OGG/Opus/MP3).
                return AudioCodecs::Encode(path, audio, format);
        }
        const auto& info = audio.GetInfo();
        ma_encoder_config ec = ma_encoder_config_init(
            enc, ToMiniaudioFormat(info.sampleType),
            info.channels, info.sampleRate);
        ma_encoder encoder;
#if defined(_WIN32) || defined(_WIN64)
        std::wstring wpath = Utf8ToWide(path);
        if (ma_encoder_init_file_w(wpath.c_str(), &ec, &encoder) != MA_SUCCESS) {
            return false;
        }
#else
        if (ma_encoder_init_file(path.c_str(), &ec, &encoder) != MA_SUCCESS) {
            return false;
        }
#endif
        ma_uint64 written = 0;
        ma_encoder_write_pcm_frames(&encoder, audio.GetData(),
                                    info.frameCount, &written);
        ma_encoder_uninit(&encoder);
        return written == info.frameCount;
    }

private:
    // cfg.deviceId "" opens the system's default; a device that is not
    // there (any more) opens nothing - the caller decides what to fall back to.
    std::unique_ptr<IAudioStream> OpenStream(const AudioStreamConfig& cfg, AudioStreamDirection direction) {
        if (!Initialize()) return nullptr;
        ma_device_id chosen{};
        const bool named = !cfg.deviceId.empty() && !cfg.systemOutput;
        if (named && !FindDevice(cfg.deviceId, direction == AudioStreamDirection::Input, chosen)) return nullptr;
        auto s = std::make_unique<MiniaudioStream>(cfg, direction);
        if (!s->Init(&context, named ? &chosen : nullptr)) return nullptr;
        return s;
    }

    // The device with this id among those there now.
    bool FindDevice(const std::string& id, bool input, ma_device_id& out) {
        std::lock_guard<std::mutex> lock(listMutex);
        ma_device_info* playback = nullptr;
        ma_uint32 playbackCount = 0;
        ma_device_info* capture = nullptr;
        ma_uint32 captureCount = 0;
        if (ma_context_get_devices(&context, &playback, &playbackCount, &capture, &captureCount) != MA_SUCCESS)
            return false;
        ma_device_info* list = input ? capture : playback;
        const ma_uint32 count = input ? captureCount : playbackCount;
        for (ma_uint32 i = 0; i < count; ++i) {
            if (DeviceKey(context.backend, list[i].id, input) != id) continue;
            out = list[i].id;
            return true;
        }
        return false;
    }

    std::vector<AudioDeviceInfo> ListDevices(bool input) {
        std::vector<AudioDeviceInfo> result;
        if (!Initialize()) return result;
        // The list is the context's own, rewritten by the next call.
        std::lock_guard<std::mutex> lock(listMutex);
        ma_device_info* playback = nullptr;
        ma_uint32 playbackCount = 0;
        ma_device_info* capture = nullptr;
        ma_uint32 captureCount = 0;
        if (ma_context_get_devices(&context,
                                   &playback, &playbackCount,
                                   &capture, &captureCount) != MA_SUCCESS) {
            return result;
        }
        ma_device_info* list = input ? capture : playback;
        ma_uint32 count = input ? captureCount : playbackCount;
        for (ma_uint32 i = 0; i < count; ++i) {
            AudioDeviceInfo info;
            info.name = list[i].name;
            info.isDefault = list[i].isDefault != 0;
            info.isInput = input;
            info.maxChannels = 2;  // miniaudio doesn't surface this here cheaply
            info.id = DeviceKey(context.backend, list[i].id, input);
            result.push_back(std::move(info));
        }
        return result;
    }

    std::shared_ptr<UCAudio> DecodeViaDecoder(ma_decoder& decoder) {
        ma_uint64 totalFrames = 0;
        ma_decoder_get_length_in_pcm_frames(&decoder, &totalFrames);

        AudioBufferInfo info;
        info.sampleRate = decoder.outputSampleRate;
        info.channels = decoder.outputChannels;
        info.sampleType = FromMiniaudioFormat(decoder.outputFormat);
        info.frameCount = static_cast<size_t>(totalFrames);
        info.durationSeconds = info.sampleRate
            ? static_cast<double>(info.frameCount) / info.sampleRate : 0.0;

        size_t totalBytes = info.TotalBytes();
        auto audio = std::make_shared<UCAudio>();
        audio->SetInfo(info);
        audio->MutableData().resize(totalBytes);

        if (totalBytes > 0) {
            ma_uint64 framesRead = 0;
            ma_decoder_read_pcm_frames(&decoder,
                                       audio->MutableData().data(),
                                       totalFrames, &framesRead);
            if (framesRead < totalFrames) {
                // Best-effort: shrink to what we actually decoded
                info.frameCount = static_cast<size_t>(framesRead);
                info.durationSeconds = info.sampleRate
                    ? static_cast<double>(framesRead) / info.sampleRate : 0.0;
                audio->MutableData().resize(info.TotalBytes());
                audio->SetInfo(info);
            }
        }
        ma_decoder_uninit(&decoder);
        return audio;
    }

    ma_context context{};
    bool initialized = false;
    std::mutex mutex;
    std::mutex listMutex;       // the context's device list
};

} // namespace

// Singleton accessor — replaces the null backend when this TU is compiled in.
IAudioBackend* GetAudioBackend() {
    static MiniaudioBackend backend;
    static bool inited = backend.Initialize();
    (void)inited;
    return &backend;
}

} // namespace UltraCanvas

#endif // ULTRACANVAS_ENABLE_AUDIO

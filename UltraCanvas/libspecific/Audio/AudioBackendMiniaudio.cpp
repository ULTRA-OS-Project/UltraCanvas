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

    bool Init(ma_context* ctx) {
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
        ma_device_config dc = ma_device_config_init(
            direction == AudioStreamDirection::Output ?
                ma_device_type_playback : ma_device_type_capture);

        if (direction == AudioStreamDirection::Output) {
            dc.playback.format = ToMiniaudioFormat(config.sampleType);
            dc.playback.channels = config.channels;
        } else {
            dc.capture.format = ToMiniaudioFormat(config.sampleType);
            dc.capture.channels = config.channels;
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

    std::unique_ptr<IAudioStream> OpenOutputStream(const AudioStreamConfig& cfg) override {
        if (!Initialize()) return nullptr;
        auto s = std::make_unique<MiniaudioStream>(cfg, AudioStreamDirection::Output);
        if (!s->Init(&context)) return nullptr;
        return s;
    }

    std::unique_ptr<IAudioStream> OpenInputStream(const AudioStreamConfig& cfg) override {
        if (!Initialize()) return nullptr;
        auto s = std::make_unique<MiniaudioStream>(cfg, AudioStreamDirection::Input);
        if (!s->Init(&context)) return nullptr;
        return s;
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
    std::vector<AudioDeviceInfo> ListDevices(bool input) {
        std::vector<AudioDeviceInfo> result;
        if (!Initialize()) return result;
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
            // Encode the ma_device_id pointer index as the opaque ID.
            info.id = (input ? "in:" : "out:") + std::to_string(i);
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

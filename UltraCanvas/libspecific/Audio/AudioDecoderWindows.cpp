// libspecific/Audio/AudioDecoderWindows.cpp
// Windows: audio files decoded by the system's Media Foundation (the source
// reader). It reads AAC and Apple Lossless in .m4a / .m4b, raw AAC (.aac) and
// Windows Media Audio; no library and no licence comes with it.
//
// Windows Server and the N editions leave the decoders out until the feature
// is installed, so SystemDecodes asks for each one.
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#ifdef ULTRACANVAS_ENABLE_AUDIO

#include "AudioSystemDecoder.h"

#ifdef ULTRACANVAS_HAS_MF_AUDIO_DECODE

#include "UltraCanvasPathUtf8.h"

#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfobjects.h>
#include <mfreadwrite.h>
#include <mftransform.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <system_error>

using Microsoft::WRL::ComPtr;

namespace UltraCanvas {
namespace AudioCodecs {

namespace {

constexpr DWORD kAudioStream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);

// COM and Media Foundation for the calling thread, for as long as this lives.
// The window's thread already has an apartment of its own, which serves as
// well and is not ours to close (RPC_E_CHANGED_MODE). Destroyed last, so it
// is declared before anything that holds an interface.
class MediaSession {
public:
    MediaSession() {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        ownsCom = SUCCEEDED(com);
        if (!ownsCom && com != RPC_E_CHANGED_MODE) return;
        started = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
    }
    ~MediaSession() {
        if (started) MFShutdown();
        if (ownsCom) CoUninitialize();
    }
    MediaSession(const MediaSession&) = delete;
    MediaSession& operator=(const MediaSession&) = delete;
    bool IsOpen() const { return started; }

private:
    bool ownsCom = false;
    bool started = false;
};

// What the reader hands out at the moment
struct OutputType {
    bool isFloat = false;
    UINT32 bits = 0;
    UINT32 channels = 0;
    UINT32 rate = 0;
    bool IsUsable() const {
        const bool known = isFloat ? bits == 32 : (bits == 8 || bits == 16 || bits == 24 || bits == 32);
        return known && channels > 0 && channels <= 64 && rate > 0;
    }
};

bool ReadOutputType(IMFSourceReader* reader, OutputType& out) {
    ComPtr<IMFMediaType> type;
    if (FAILED(reader->GetCurrentMediaType(kAudioStream, &type)) || !type) return false;
    GUID subtype = {};
    if (FAILED(type->GetGUID(MF_MT_SUBTYPE, &subtype))) return false;
    out.isFloat = subtype == MFAudioFormat_Float;
    if (!out.isFloat && subtype != MFAudioFormat_PCM) return false;
    out.bits = MFGetAttributeUINT32(type.Get(), MF_MT_AUDIO_BITS_PER_SAMPLE, 0);
    out.channels = MFGetAttributeUINT32(type.Get(), MF_MT_AUDIO_NUM_CHANNELS, 0);
    out.rate = MFGetAttributeUINT32(type.Get(), MF_MT_AUDIO_SAMPLES_PER_SECOND, 0);
    return out.IsUsable();
}

// Decoded to float where the decoder offers it, else to whole numbers: the
// Apple Lossless one offers only those.
bool AskForSamples(IMFSourceReader* reader, OutputType& out) {
    for (const GUID& subtype : { MFAudioFormat_Float, MFAudioFormat_PCM }) {
        ComPtr<IMFMediaType> wanted;
        if (FAILED(MFCreateMediaType(&wanted))) return false;
        wanted->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        wanted->SetGUID(MF_MT_SUBTYPE, subtype);
        if (SUCCEEDED(reader->SetCurrentMediaType(kAudioStream, nullptr, wanted.Get())) && ReadOutputType(reader, out))
            return true;
    }
    return false;
}

// Little-endian, as every Windows is. Returns false when the sound gets too
// long to hold.
bool AppendSamples(const BYTE* data, size_t bytes, const OutputType& type, std::vector<float>& out) {
    const size_t width = type.bits / 8;
    const size_t frameBytes = width * type.channels;
    const size_t count = bytes / frameBytes * type.channels;
    if (out.size() + count > kMaxDecodedSamples) return false;
    const size_t start = out.size();
    out.resize(start + count);
    float* to = out.data() + start;
    if (type.isFloat) {
        std::memcpy(to, data, count * sizeof(float));
        return true;
    }
    for (size_t i = 0; i < count; ++i) {
        const BYTE* p = data + i * width;
        switch (type.bits) {
            case 8:                                  // unsigned, as in a WAV
                to[i] = (static_cast<int>(p[0]) - 128) / 128.0f;
                break;
            case 16: {
                int16_t v;
                std::memcpy(&v, p, sizeof(v));
                to[i] = v / 32768.0f;
                break;
            }
            case 24: {
                const uint32_t v = (static_cast<uint32_t>(p[0]) << 8) | (static_cast<uint32_t>(p[1]) << 16) |
                                   (static_cast<uint32_t>(p[2]) << 24);
                to[i] = static_cast<float>(static_cast<int32_t>(v) / 2147483648.0);
                break;
            }
            default: {
                int32_t v;
                std::memcpy(&v, p, sizeof(v));
                to[i] = static_cast<float>(v / 2147483648.0);
                break;
            }
        }
    }
    return true;
}

bool HasDecoder(const GUID& subtype) {
    MFT_REGISTER_TYPE_INFO input = { MFMediaType_Audio, subtype };
    IMFActivate** found = nullptr;
    UINT32 count = 0;
    const UINT32 flags = MFT_ENUM_FLAG_SYNCMFT | MFT_ENUM_FLAG_ASYNCMFT | MFT_ENUM_FLAG_LOCALMFT;
    if (FAILED(MFTEnumEx(MFT_CATEGORY_AUDIO_DECODER, flags, &input, nullptr, &found, &count))) return false;
    for (UINT32 i = 0; i < count; ++i) found[i]->Release();
    CoTaskMemFree(found);
    return count > 0;
}

// Matroska is a container: what matters is that Windows opens it (10 and
// later). Media Foundation finds the reader for a file by this registry key,
// so its presence is the answer. MFGetSupportedMimeTypes would say the same,
// but Wine does not have it and ends the program at the call.
bool OpensExtension(const wchar_t* extension) {
    const std::wstring key =
        std::wstring(L"SOFTWARE\\Microsoft\\Windows Media Foundation\\ByteStreamHandlers\\") + extension;
    HKEY handle = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key.c_str(), 0, KEY_READ, &handle) != ERROR_SUCCESS) return false;
    RegCloseKey(handle);
    return true;
}

} // namespace

std::shared_ptr<UCAudio> SystemDecode(const std::string& path) {
    MediaSession session;
    if (!session.IsOpen()) return nullptr;

    std::error_code ec;
    std::filesystem::path file = std::filesystem::absolute(PathFromUtf8(path), ec);
    if (ec) file = PathFromUtf8(path);
    ComPtr<IMFSourceReader> reader;
    if (FAILED(MFCreateSourceReaderFromURL(file.wstring().c_str(), nullptr, &reader)) || !reader) return nullptr;

    // The first sound only: the cover picture of an .m4a is a stream too
    reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE);
    if (FAILED(reader->SetStreamSelection(kAudioStream, TRUE))) return nullptr;
    OutputType type;
    if (!AskForSamples(reader.Get(), type)) return nullptr;

    std::vector<float> samples;
    for (;;) {
        DWORD flags = 0;
        ComPtr<IMFSample> sample;
        // An error in the middle of a file keeps what was decoded before it
        if (FAILED(reader->ReadSample(kAudioStream, 0, nullptr, &flags, nullptr, &sample))) break;
        if (flags & MF_SOURCE_READERF_ERROR) break;
        if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
            // HE-AAC: the real rate and channel count are known only once the
            // first packet is decoded. Sound that changes later on ends here.
            OutputType now;
            if (!ReadOutputType(reader.Get(), now)) break;
            if (!samples.empty() && (now.rate != type.rate || now.channels != type.channels)) break;
            type = now;
        }
        if (sample) {
            ComPtr<IMFMediaBuffer> buffer;
            BYTE* data = nullptr;
            DWORD bytes = 0;
            if (FAILED(sample->ConvertToContiguousBuffer(&buffer)) || !buffer) break;
            if (FAILED(buffer->Lock(&data, nullptr, &bytes))) break;
            const bool fits = AppendSamples(data, bytes, type, samples);
            buffer->Unlock();
            if (!fits) break;
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
    }

    return MakeFloatAudio(samples, static_cast<int>(type.rate), static_cast<int>(type.channels),
                          AudioFormatFromExtension(PathToUtf8(file.extension())));
}

bool SystemDecodes(PlatformAudio kind) {
    MediaSession session;
    if (!session.IsOpen()) return false;
    switch (kind) {
        case PlatformAudio::AAC:          return HasDecoder(MFAudioFormat_AAC);
        case PlatformAudio::WindowsMedia: return HasDecoder(MFAudioFormat_WMAudioV8);
        case PlatformAudio::Matroska:     return OpensExtension(L".mka");
    }
    return false;
}

const char* SystemDecoderName() { return "Media Foundation"; }

} // namespace AudioCodecs
} // namespace UltraCanvas

#endif // ULTRACANVAS_HAS_MF_AUDIO_DECODE
#endif // ULTRACANVAS_ENABLE_AUDIO

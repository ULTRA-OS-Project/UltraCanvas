// libspecific/Audio/AudioCodecsExtra.h
// Optional audio encoders/decoders beyond miniaudio's built-ins, backed by
// system codec libraries detected at configure time:
//   FLAC encode        - libFLAC            (ULTRACANVAS_HAS_LIBFLAC)
//   Ogg Vorbis enc/dec - libvorbis family   (ULTRACANVAS_HAS_VORBIS)
//   Opus encode        - libopusenc         (ULTRACANVAS_HAS_OPUSENC)
//   Opus decode        - opusfile           (ULTRACANVAS_HAS_OPUSFILE)
//   MP3 encode         - LAME               (ULTRACANVAS_HAS_LAME)
//   AAC decode         - FAAD2              (ULTRACANVAS_HAS_FAAD)
//                        fdk-aac            (ULTRACANVAS_HAS_FDKAAC)
//   Anything else      - the system's own decoder (AudioSystemDecoder.h):
//                        GStreamer, Media Foundation or AudioToolbox
// Every entry degrades gracefully: a codec that was not compiled in simply
// reports false / null, and the supported-format inventory never lists it.
// The AAC libraries and the GStreamer route live in AudioCodecsAAC.cpp.
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasAudio.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace AudioCodecs {

// True when an encoder for `format` was compiled in (beyond miniaudio's WAV).
bool CanEncode(AudioFormat format);

// Encode `audio` to `path` in `format`. Returns false when the format's
// encoder is not compiled in, the audio is invalid, or encoding fails.
bool Encode(const std::string& path, const UCAudio& audio, AudioFormat format);

// Try to decode a file miniaudio could not read (Ogg Vorbis, Opus, AAC/M4A,
// plus whatever the system's decoder covers). Returns null when the file
// is not handled or no decoder for it is compiled in.
std::shared_ptr<UCAudio> TryDecode(const std::string& path);

// What the system's own decoder is asked about: these depend on what is
// installed on this computer (GStreamer plugins, the media features of a
// Windows Server or N edition), not on how UltraCanvas was built.
enum class PlatformAudio {
    AAC, WindowsMedia, Matroska,
    // The rarer ones, asked of GStreamer alone: the other systems are given
    // such a file to try, and do not say beforehand.
    DolbyDigital, DolbyDigitalPlus, DTS, AMR, AMRWideband, Speex, WavPack, MonkeysAudio, Musepack, TrueAudio,
    RealAudio, SunAudio, TrackerMusic
};
constexpr int kPlatformAudioKinds = static_cast<int>(PlatformAudio::TrackerMusic) + 1;

// A type of file only the system's decoder reads.
struct PlatformFormat {
    PlatformAudio kind;
    std::string extension;
    std::vector<std::string> aliases;
    std::string description;
    // Set where other files have that name too: is this one a sound?
    std::function<bool(const std::string& path)> probeFile = nullptr;
};
const std::vector<PlatformFormat>& PlatformFormats();

// Is this, by its name, one of those - and not AAC, which has libraries of its
// own? Then the system comes before miniaudio, which looks for MP3 frames in
// any file, and would play the DTS in a WAV file as noise.
bool IsForPlatformFirst(const std::string& path);

// Does the system's decoder read this kind, on this computer? Asked of the
// system once, at the first call - on Linux that starts GStreamer.
bool PlatformDecodes(PlatformAudio kind);

// The system decoder this build uses ("GStreamer", "Media Foundation",
// "AudioToolbox"), empty when it has none. Having one says nothing about any
// one format: that is PlatformDecodes.
const char* PlatformDecoderName();

// The AAC library this build carries ("FAAD2", "fdk-aac"), empty without one.
const char* AacLibraryName();

// True when AAC can be decoded here - through FAAD2, fdk-aac, or the system.
bool CanDecodeAac();

// Decode an AAC bitstream: a raw ADTS/ADIF .aac, or the AAC track of an
// MPEG-4 container (.m4a/.m4b/.mp4). Null when the file is neither, or when no
// AAC library was compiled in.
std::shared_ptr<UCAudio> TryDecodeAac(const std::string& path);

// Last-resort decode through the system's decoder, which covers the formats
// no in-tree codec does (AAC without a library, ALAC, WMA ...). Null when the
// build has none or the file is not one it can read.
std::shared_ptr<UCAudio> TryDecodePlatform(const std::string& path);

// A one-sentence, user-facing explanation of why `path` could not be decoded -
// naming the codec found inside an MPEG-4 container and the library that would
// unlock it. Empty when there is nothing specific to say, in which case the
// caller's generic "unsupported or damaged" wording is the better message.
// `missing` is set to the decoder, where the lack of one is the reason.
std::string DescribeDecodeFailure(const std::string& path, MissingAudioDecoder& missing);

} // namespace AudioCodecs
} // namespace UltraCanvas

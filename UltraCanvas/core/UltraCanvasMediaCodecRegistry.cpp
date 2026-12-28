// core/UltraCanvasMediaCodecRegistry.cpp
// Audio/video codec registry (see UltraCanvasMediaCodecRegistry.h). Holds the
// built-in codec table this build was compiled with — the ULTRACANVAS_HAS_*
// gates CMake sets — and whatever an application or plugin registers on top of
// it, and answers the "is this that kind of file" / "can we decode it"
// questions from that one place.
// Version: 0.4.0 - AIFF is read on every platform (miniaudio); AAC, WMA and
//                  Matroska audio say what this computer decodes
// Version: 0.3.0 - rewrapVideo (merged like convertVideo; it claims nothing about encoding)
// Version: 0.2.0 - convertVideo (merged like the audio callbacks; it makes the entry canEncode)
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasMediaCodecRegistry.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <mutex>
#include "UltraCanvasPathUtf8.h"
#ifdef ULTRACANVAS_ENABLE_AUDIO
#include "../libspecific/Audio/AudioCodecsExtra.h"
#endif

namespace UltraCanvas {

namespace {

std::string NormalizeExtension(const std::string& ext) {
    std::string out = ext;
    if (!out.empty() && out[0] == '.') out.erase(0, 1);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

std::string ExtensionOfPath(const std::string& path) {
    const size_t dot = path.find_last_of('.');
    const size_t slash = path.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return {};
    return NormalizeExtension(path.substr(dot + 1));
}

// Entries are held by shared_ptr and replaced rather than mutated, so a
// snapshot handed to a caller stays valid however the registry changes after.
using Entry = std::shared_ptr<MediaCodecRegistration>;

struct Registry {
    std::mutex mutex;
    std::vector<Entry> entries;
    std::once_flag builtins;
};

Registry& Store() {
    static Registry registry;
    return registry;
}

// Index of the entry for this kind + extension, or npos. Caller holds the lock.
size_t IndexOf(const std::vector<Entry>& entries, MediaCodecKind kind,
               const std::string& extension) {
    for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i]->kind == kind && entries[i]->extension == extension) return i;
    }
    return static_cast<size_t>(-1);
}

// "Wins where it offers more": capabilities are OR-ed, aliases unioned, and
// every other field of the incoming registration is taken when it carries one.
// A registration that only adds an encoder therefore cannot silently drop the
// decoder that was already there — UnregisterMediaCodec is how you replace an
// entry outright.
void MergeInto(MediaCodecRegistration& target, const MediaCodecRegistration& incoming) {
    target.canDecode = target.canDecode || incoming.canDecode;
    target.canEncode = target.canEncode || incoming.canEncode;
    if (!incoming.description.empty()) target.description = incoming.description;
    if (!incoming.provider.empty())    target.provider = incoming.provider;
    if (!incoming.notes.empty())       target.notes = incoming.notes;
    if (incoming.decodeAudio)          target.decodeAudio = incoming.decodeAudio;
    if (incoming.encodeAudio)          target.encodeAudio = incoming.encodeAudio;
    if (incoming.convertVideo)         target.convertVideo = incoming.convertVideo;
    if (incoming.rewrapVideo)          target.rewrapVideo = incoming.rewrapVideo;
    if (incoming.probeFile)            target.probeFile = incoming.probeFile;
    for (const std::string& alias : incoming.aliases) {
        const std::string a = NormalizeExtension(alias);
        if (a.empty() || a == target.extension) continue;
        if (std::find(target.aliases.begin(), target.aliases.end(), a) == target.aliases.end()) {
            target.aliases.push_back(a);
        }
    }
}

// ===== CONTENT PROBES =====

// An MPEG transport stream is 188-byte packets, each starting with the sync
// byte 0x47. Three consecutive boundaries is enough to separate one from a
// TypeScript file that happens to begin with a 'G' — and ".ts" is TypeScript
// far more often than it is video, so nothing may claim it by name alone.
bool LooksLikeMpegTransportStream(const std::string& filePath) {
    std::ifstream f(UltraCanvas::PathFromUtf8(filePath), std::ios::binary);
    if (!f) return false;
    char buf[188 * 2 + 1] = {0};
    f.read(buf, sizeof(buf));
    if (f.gcount() < static_cast<std::streamsize>(sizeof(buf))) return false;
    return buf[0] == 0x47 && buf[188] == 0x47 && buf[188 * 2] == 0x47;
}

// ===== BUILT-INS =====

MediaCodecRegistration Audio(const char* ext, std::vector<std::string> aliases,
                             const char* description, bool decode, bool encode,
                             const char* provider, const char* notes) {
    MediaCodecRegistration c;
    c.extension = ext;
    c.aliases = std::move(aliases);
    c.description = description;
    c.kind = MediaCodecKind::Audio;
    c.canDecode = decode;
    c.canEncode = encode;
    c.provider = provider;
    c.notes = notes;
    return c;
}

MediaCodecRegistration Video(const char* ext, std::vector<std::string> aliases,
                             const char* description, bool decode, bool encode,
                             const char* provider, const char* notes) {
    MediaCodecRegistration c = Audio(ext, std::move(aliases), description,
                                     decode, encode, provider, notes);
    c.kind = MediaCodecKind::Video;
    return c;
}

// Formats the framework knows by name are registered whether or not this build
// can decode them: a recognised-but-unsupported entry is what lets the media
// viewer show an audio transport and the reason it is silent, instead of
// mistaking an .m4a for a picture. The format inventory skips those entries,
// so what it advertises stays exactly what can be opened here - for the
// formats the system decodes, on this computer: they are asked for, because a
// Linux without GStreamer's AAC plugin was offered .m4a and then failed on
// every one.
void AddBuiltinAudioCodecs() {
#ifdef ULTRACANVAS_ENABLE_AUDIO
    RegisterMediaCodec(Audio("wav", {}, "Waveform audio", true, true,
                             "miniaudio (dr_wav)", ""));

#ifdef ULTRACANVAS_HAS_LAME
    RegisterMediaCodec(Audio("mp3", {}, "MPEG layer III audio", true, true,
                             "miniaudio (dr_mp3) + LAME", ""));
#else
    RegisterMediaCodec(Audio("mp3", {}, "MPEG layer III audio", true, false,
                             "miniaudio (dr_mp3)", "saving requires LAME (libmp3lame)"));
#endif

#ifdef ULTRACANVAS_HAS_LIBFLAC
    RegisterMediaCodec(Audio("flac", {}, "Free Lossless Audio Codec", true, true,
                             "miniaudio (dr_flac) + libFLAC", ""));
#else
    RegisterMediaCodec(Audio("flac", {}, "Free Lossless Audio Codec", true, false,
                             "miniaudio (dr_flac)", "saving requires libFLAC"));
#endif

#ifdef ULTRACANVAS_HAS_VORBIS
    RegisterMediaCodec(Audio("ogg", { "oga" }, "Ogg Vorbis audio", true, true,
                             "libvorbis (vorbisfile + vorbisenc)", ""));
#else
    RegisterMediaCodec(Audio("ogg", { "oga" }, "Ogg Vorbis audio", false, false,
                             "", "needs libvorbis (vorbisfile + vorbisenc)"));
#endif

    {
        bool opusDecode = false, opusEncode = false;
#ifdef ULTRACANVAS_HAS_OPUSFILE
        opusDecode = true;
#endif
#ifdef ULTRACANVAS_HAS_OPUSENC
        opusEncode = true;
#endif
        RegisterMediaCodec(Audio("opus", {}, "Opus audio", opusDecode, opusEncode,
                                 (opusDecode || opusEncode) ? "opusfile + libopusenc" : "",
                                 (opusDecode || opusEncode) ? ""
                                                            : "needs opusfile / libopusenc"));
    }

    // miniaudio reads AIFF with the reader it has for WAV, on every platform;
    // a compressed AIFF-C goes on to the system's decoder.
    RegisterMediaCodec(Audio("aiff", { "aif", "aifc" }, "Audio Interchange File Format", true, false,
                             "miniaudio (dr_wav)", "saving is not supported"));

    // AAC: through FAAD2 or fdk-aac where the build has one (the MPEG-4 sample
    // table is then read in-tree by Mp4AudioDemux), else by the system.
    using AudioCodecs::PlatformAudio;
    const std::string system = AudioCodecs::PlatformDecoderName();
    {
        const std::string library = AudioCodecs::AacLibraryName();
        const bool aac = AudioCodecs::CanDecodeAac();
        const std::string provider = !aac ? std::string() : library.empty() ? system : library;
        const char* notes = aac ? "saving is not supported"
#if defined(ULTRACANVAS_HAS_GST_AUDIO_DECODE)
                                : "needs a GStreamer AAC decoder (gst-libav)";
#elif defined(ULTRACANVAS_HAS_MF_AUDIO_DECODE)
                                : "needs the Media Feature Pack of Windows";
#else
                                : "needs FAAD2 or fdk-aac";
#endif
        RegisterMediaCodec(Audio("m4a", { "m4b" }, "MPEG-4 audio (AAC)", aac, false, provider.c_str(), notes));
        RegisterMediaCodec(Audio("aac", {}, "Raw AAC bitstream (ADTS)", aac, false, provider.c_str(), notes));
    }

    // Formats only the system's decoder reaches. Registered either way so the
    // viewer classifies them; decodable only where it says it reads them.
    const auto addSystemFormat = [&system](const char* ext, const char* description, PlatformAudio kind) {
        const bool decodes = AudioCodecs::PlatformDecodes(kind);
        const std::string notes = decodes ? "saving is not supported"
                                : system.empty() ? "no decoder for it in this build"
                                                 : system + " has no decoder for it on this computer";
        RegisterMediaCodec(Audio(ext, {}, description, decodes, false, decodes ? system.c_str() : "", notes.c_str()));
    };
    addSystemFormat("wma", "Windows Media Audio", PlatformAudio::WindowsMedia);
    addSystemFormat("mka", "Matroska audio", PlatformAudio::Matroska);
#endif  // ULTRACANVAS_ENABLE_AUDIO
}

// Video decoding stays with the platform backend (GStreamer / Media Foundation
// / AVFoundation); what is registered here is that backend's demuxer/muxer
// matrix. canEncode is true only for the containers the capture session can
// actually mux — MuxerFor() in the backend — while everything else it can
// demux is registered decode-only rather than left out, because omitting it
// made the open dialog refuse files the player then played perfectly well.
void AddBuiltinVideoCodecs() {
#ifdef ULTRACANVAS_ENABLE_VIDEO
#if defined(__ANDROID__)
    // Before __linux__ (bionic defines both). AMediaExtractor demuxes these
    // (Android's supported media formats); the recorder muxes MP4 only
    // (libspecific/Video/VideoBackendAndroidCapture.cpp fails Start() for
    // any other container).
    const char* p = "MediaCodec";
    const char* n = "codec availability depends on the device's decoders";
    RegisterMediaCodec(Video("mp4",  { "m4v" }, "MPEG-4 container",      true, true,  p, n));
    RegisterMediaCodec(Video("3gp",  { "3g2" }, "3GPP video",            true, false, p, n));
    RegisterMediaCodec(Video("mkv",  {},        "Matroska video",        true, false, p, n));
    RegisterMediaCodec(Video("webm", {},        "WebM video",            true, false, p, n));
    RegisterMediaCodec(Video("m2ts", { "mts" }, "MPEG transport stream", true, false, p, n));
#elif defined(__linux__)
    const char* p = "GStreamer";
    const char* n = "codec availability depends on installed GStreamer plugins";
    RegisterMediaCodec(Video("mp4",  { "m4v" }, "MPEG-4 container",      true, true,  p, n));
    RegisterMediaCodec(Video("mov",  {},        "QuickTime movie",       true, true,  p, n));
    RegisterMediaCodec(Video("mkv",  {},        "Matroska video",        true, true,  p, n));
    RegisterMediaCodec(Video("webm", {},        "WebM video",            true, true,  p, n));
    RegisterMediaCodec(Video("avi",  {},        "AVI video",             true, true,  p, n));
    RegisterMediaCodec(Video("wmv",  { "asf" }, "Windows Media video",   true, false, p, n));
    RegisterMediaCodec(Video("flv",  {},        "Flash video",           true, false, p, n));
    RegisterMediaCodec(Video("mpg",  { "mpeg", "mpe", "m2v" },
                             "MPEG program stream",                      true, false, p, n));
    RegisterMediaCodec(Video("ogv",  { "ogm" }, "Ogg video",             true, false, p, n));
    RegisterMediaCodec(Video("3gp",  { "3g2" }, "3GPP video",            true, false, p, n));
    RegisterMediaCodec(Video("m2ts", { "mts" }, "MPEG transport stream", true, false, p, n));
#elif defined(_WIN32)
    const char* p = "Media Foundation";
    const char* n = "codec availability depends on installed Media Foundation codecs";
    RegisterMediaCodec(Video("mp4",  { "m4v" }, "MPEG-4 container",      true, true,  p, n));
    RegisterMediaCodec(Video("mov",  {},        "QuickTime movie",       true, false, p, n));
    RegisterMediaCodec(Video("mkv",  {},        "Matroska video",        true, false, p, n));
    RegisterMediaCodec(Video("webm", {},        "WebM video",            true, false, p, n));
    RegisterMediaCodec(Video("avi",  {},        "AVI video",             true, false, p, n));
    RegisterMediaCodec(Video("wmv",  { "asf" }, "Windows Media video",   true, false, p, n));
    RegisterMediaCodec(Video("3gp",  { "3g2" }, "3GPP video",            true, false, p, n));
    RegisterMediaCodec(Video("m2ts", { "mts" }, "MPEG transport stream", true, false, p, n));
#else   // macOS / AVFoundation
    const char* p = "AVFoundation";
    const char* n = "";
    RegisterMediaCodec(Video("mp4",  { "m4v" }, "MPEG-4 container",      true, true,  p, n));
    RegisterMediaCodec(Video("mov",  {},        "QuickTime movie",       true, true,  p, n));
    RegisterMediaCodec(Video("3gp",  { "3g2" }, "3GPP video",            true, false, p, n));
#endif

#if defined(__linux__) || defined(_WIN32)
    // The bare ".ts", decided by content — see LooksLikeMpegTransportStream.
    {
        MediaCodecRegistration ts = Video("ts", {}, "MPEG transport stream",
                                          true, false, p, n);
        ts.probeFile = LooksLikeMpegTransportStream;
        RegisterMediaCodec(ts);
    }
#endif
#endif  // ULTRACANVAS_ENABLE_VIDEO
}

// Caller must NOT hold the lock: the Add* helpers go back through the public
// RegisterMediaCodec, which takes it (and does not come back here). Asking the
// system's decoder can take a moment - on Linux GStreamer's first start lists
// its plugins -, so a second thread waits here instead of finding half a list.
void EnsureBuiltins() {
    std::call_once(Store().builtins, [] {
        AddBuiltinAudioCodecs();
        AddBuiltinVideoCodecs();
    });
}

} // namespace

// ===== PUBLIC SURFACE =====

bool MediaCodecRegistration::MatchesExtension(const std::string& ext) const {
    const std::string e = NormalizeExtension(ext);
    if (e.empty()) return false;
    if (e == extension) return true;
    return std::find(aliases.begin(), aliases.end(), e) != aliases.end();
}

void RegisterMediaCodec(const MediaCodecRegistration& codec) {
    MediaCodecRegistration normalized = codec;
    normalized.extension = NormalizeExtension(normalized.extension);
    if (normalized.extension.empty()) return;
    // Bringing a converter is the claim that the type is written; the two
    // cannot disagree.
    if (normalized.convertVideo) normalized.canEncode = true;
    std::vector<std::string> aliases;
    for (const std::string& alias : normalized.aliases) {
        const std::string a = NormalizeExtension(alias);
        if (a.empty() || a == normalized.extension) continue;
        if (std::find(aliases.begin(), aliases.end(), a) == aliases.end()) aliases.push_back(a);
    }
    normalized.aliases = std::move(aliases);

    std::lock_guard<std::mutex> lock(Store().mutex);
    auto& entries = Store().entries;
    const size_t at = IndexOf(entries, normalized.kind, normalized.extension);
    if (at == static_cast<size_t>(-1)) {
        entries.push_back(std::make_shared<MediaCodecRegistration>(std::move(normalized)));
        return;
    }
    // Copy-on-write so a snapshot someone else is holding does not change
    // under them.
    auto merged = std::make_shared<MediaCodecRegistration>(*entries[at]);
    MergeInto(*merged, normalized);
    entries[at] = std::move(merged);
}

void UnregisterMediaCodec(MediaCodecKind kind, const std::string& extension) {
    const std::string ext = NormalizeExtension(extension);
    if (ext.empty()) return;
    std::lock_guard<std::mutex> lock(Store().mutex);
    auto& entries = Store().entries;
    entries.erase(std::remove_if(entries.begin(), entries.end(),
                                 [&](const Entry& e) {
                                     return e->kind == kind && e->extension == ext;
                                 }),
                  entries.end());
}

void RegisterBuiltinMediaCodecs() {
    EnsureBuiltins();
}

std::vector<MediaCodecRegistration> GetRegisteredMediaCodecs(MediaCodecKind kind) {
    EnsureBuiltins();
    std::vector<MediaCodecRegistration> out;
    std::lock_guard<std::mutex> lock(Store().mutex);
    for (const Entry& e : Store().entries) {
        if (e->kind == kind) out.push_back(*e);
    }
    return out;
}

std::shared_ptr<const MediaCodecRegistration> FindMediaCodecForFile(
        MediaCodecKind kind, const std::string& filePath) {
    EnsureBuiltins();
    const std::string ext = ExtensionOfPath(filePath);
    if (ext.empty()) return nullptr;

    Entry match;
    {
        std::lock_guard<std::mutex> lock(Store().mutex);
        for (const Entry& e : Store().entries) {
            if (e->kind == kind && e->MatchesExtension(ext)) { match = e; break; }
        }
    }
    // The probe runs outside the lock: it touches the filesystem, and a codec
    // author's callback must never be able to deadlock the registry.
    if (!match) return nullptr;
    if (match->probeFile && !match->probeFile(filePath)) return nullptr;
    return match;
}

std::shared_ptr<const MediaCodecRegistration> FindMediaCodecByExtension(
        MediaCodecKind kind, const std::string& extension) {
    EnsureBuiltins();
    const std::string ext = NormalizeExtension(extension);
    if (ext.empty()) return nullptr;
    std::lock_guard<std::mutex> lock(Store().mutex);
    for (const Entry& e : Store().entries) {
        if (e->kind == kind && e->MatchesExtension(ext)) return e;
    }
    return nullptr;
}

bool IsMediaFileOfKind(MediaCodecKind kind, const std::string& filePath) {
    return FindMediaCodecForFile(kind, filePath) != nullptr;
}

bool CanDecodeMediaFile(MediaCodecKind kind, const std::string& filePath) {
    const auto codec = FindMediaCodecForFile(kind, filePath);
    return codec && codec->canDecode;
}

bool CanEncodeMediaExtension(MediaCodecKind kind, const std::string& extension) {
    const auto codec = FindMediaCodecByExtension(kind, extension);
    return codec && codec->canEncode;
}

} // namespace UltraCanvas

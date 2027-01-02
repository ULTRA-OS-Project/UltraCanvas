// Tests/AudioDecodeTest.cpp
// The list of audio formats UltraCanvas says it opens, held to real files: a
// format on it has to decode - right channels, length, pitch and level - and
// one that is not on it must not. The list is what the open dialogs offer, and
// a Linux without GStreamer's AAC plugin used to offer .m4a and fail on every
// one, while Windows and macOS had a decoder and did not use it.
//
// The files are Tests/fixtures/audio-tone* (make-audio-fixtures.sh): 440 Hz on
// the left, 880 Hz on the right, at half volume; audio-silence* hold nothing,
// for want of an encoder.
//
// UC_AUDIO_EXPECT names what this computer must open and save, whatever the
// list says, so a CI row notices a decoder that went missing:
//   UC_AUDIO_EXPECT="load=m4a,aac,alac,aiff save=opus"
// Headless. Exits non-zero on any failure.
// Author: UltraCanvas Framework

#include "UltraCanvasAudio.h"
#include "UltraCanvasAudioPlayer.h"
#include "UltraCanvasMediaCodecRegistry.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSupportedFormats.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

constexpr double kPi = 3.14159265358979323846;
#if defined(__linux__) && !defined(__ANDROID__)
constexpr bool kGStreamer = true;       // the system's decoder, asked about every format
#else
constexpr bool kGStreamer = false;
#endif

int failures = 0;

void Check(bool ok, const std::string& what, const std::string& detail = std::string()) {
    std::printf("%s %s%s%s\n", ok ? "PASS" : "FAIL", what.c_str(), detail.empty() ? "" : ": ", detail.c_str());
    std::fflush(stdout);
    if (!ok) ++failures;
}

struct Fixture {
    const char* file;
    const char* name;        // as UC_AUDIO_EXPECT and the list have it
    int rate;               // 0: the decoder's choice
    double seconds;
    // Apple Lossless shares .m4a with AAC, and a system may read one and not
    // the other, as with the several formats of a .ra; such a file is only
    // held to UC_AUDIO_EXPECT
    bool ownExtension = true;
    // Only GStreamer is asked about the rarer ones: another system may read
    // one that is not on the list
    bool rare = false;
    int channels = 2;       // 1: the left tone alone
    bool silent = false;
    bool mixed = false;     // the player sets the volume and how far apart the sides are
};

const Fixture kFixtures[] = {
    { "audio-tone.m4a",      "m4a",  44100, 1.0 },
    { "audio-tone.aac",      "aac",  44100, 1.0 },
    { "audio-tone-alac.m4a", "alac", 22050, 0.5, false },
    { "audio-tone.wma",      "wma",  44100, 1.0 },
    { "audio-tone.mka",      "mka",  22050, 0.5 },
    { "audio-tone.aiff",     "aiff", 22050, 0.5 },
    { "audio-tone.aifc",     "aifc", 22050, 0.5 },
    { "audio-tone.ogg",      "ogg",  44100, 1.0 },
    { "audio-tone.opus",     "opus", 48000, 1.0 },
    { "audio-tone.ac3",      "ac3",  48000, 0.5, true, true },
    { "audio-tone.eac3",     "eac3", 48000, 0.5, true, true },
    { "audio-tone.dts",      "dts",  48000, 0.5, true, true },
    { "audio-tone.spx",      "spx",  32000, 0.5, true, true, 1 },
    { "audio-tone.wv",       "wv",   22050, 0.5, true, true },
    { "audio-tone.tta",      "tta",  22050, 0.5, true, true },
    { "audio-tone.mpc",      "mpc",  44100, 0.5, true, true },
    { "audio-tone.au",       "au",   22050, 0.5, true, true },
    { "audio-tone.ra",       "ra",   44100, 0.5, false, true },
    { "audio-tone.mod",      "mod",  0,     0.7, true, true, 2, false, true },
    { "audio-silence.ape",   "ape",  22050, 0.5, true, true, 2, true },
    { "audio-silence.amr",   "amr",  8000,  0.5, true, true, 1, true },
};

float SampleAt(const UCAudio& audio, size_t index) {
    const uint8_t* data = audio.GetData();
    switch (audio.GetInfo().sampleType) {
        case AudioSampleType::PCM_S16: {
            int16_t v;
            std::memcpy(&v, data + index * 2, sizeof(v));
            return v / 32768.0f;
        }
        case AudioSampleType::PCM_S24: {
            const uint8_t* p = data + index * 3;
            const uint32_t v = (static_cast<uint32_t>(p[0]) << 8) | (static_cast<uint32_t>(p[1]) << 16) |
                               (static_cast<uint32_t>(p[2]) << 24);
            return static_cast<float>(static_cast<int32_t>(v) / 2147483648.0);
        }
        case AudioSampleType::PCM_S32: {
            int32_t v;
            std::memcpy(&v, data + index * 4, sizeof(v));
            return static_cast<float>(v / 2147483648.0);
        }
        case AudioSampleType::PCM_F32: break;
    }
    float v;
    std::memcpy(&v, data + index * 4, sizeof(v));
    return v;
}

// How loud `frequency` is in one channel (Goertzel's sum, as an amplitude),
// over the middle half: a lossy codec fades in and out.
double Loudness(const UCAudio& audio, int channel, double frequency) {
    const AudioBufferInfo& info = audio.GetInfo();
    const size_t from = info.frameCount / 4, to = info.frameCount - info.frameCount / 4;
    double re = 0.0, im = 0.0;
    for (size_t i = from; i < to; ++i) {
        const double v = SampleAt(audio, i * static_cast<size_t>(info.channels) + static_cast<size_t>(channel));
        const double phase = 2.0 * kPi * frequency * static_cast<double>(i) / info.sampleRate;
        re += v * std::cos(phase);
        im += v * std::sin(phase);
    }
    return to > from ? 2.0 * std::sqrt(re * re + im * im) / static_cast<double>(to - from) : 0.0;
}

// Empty when `audio` is the tone of `fixture`, else what is wrong with it.
std::string WhatIsWrong(const std::shared_ptr<UCAudio>& audio, const Fixture& fixture) {
    if (!audio || !audio->IsValid()) return "nothing decoded";
    const AudioBufferInfo& info = audio->GetInfo();
    char text[200];
    if (info.channels != fixture.channels || (fixture.rate && info.sampleRate != fixture.rate)) {
        std::snprintf(text, sizeof text, "%d channels at %d Hz, want %d at %d", info.channels, info.sampleRate,
                      fixture.channels, fixture.rate);
        return text;
    }
    // Lossy codecs pad the start and the end
    if (std::fabs(info.durationSeconds - fixture.seconds) > 0.12) {
        std::snprintf(text, sizeof text, "%.3f s, want %.1f s", info.durationSeconds, fixture.seconds);
        return text;
    }
    if (fixture.silent) return {};
    const double left = Loudness(*audio, 0, 440.0), leftWrong = Loudness(*audio, 0, 880.0);
    const bool mono = fixture.channels == 1;
    const double right = mono ? 0.5 : Loudness(*audio, 1, 880.0), rightWrong = mono ? 0.0 : Loudness(*audio, 1, 440.0);
    if (fixture.mixed && left > 0.2 && right > 0.2 && leftWrong < left / 2 && rightWrong < right / 2) return {};
    if (std::fabs(left - 0.5) > 0.1 || std::fabs(right - 0.5) > 0.1 || leftWrong > 0.05 || rightWrong > 0.05) {
        std::snprintf(text, sizeof text, "440 Hz left %.3f, 880 Hz right %.3f (want 0.5), crossed %.3f %.3f", left,
                      right, leftWrong, rightWrong);
        return text;
    }
    return {};
}

bool IsListed(const std::string& extension) {
    for (const auto& format : UltraCanvasSupportedFormats::GetByCategory(MediaFormatCategory::Audio)) {
        if (!format.canLoad) continue;
        if (format.extension == extension) return true;
        for (const auto& alias : format.aliases)
            if (alias == extension) return true;
    }
    return false;
}

bool SavesTo(const std::string& extension) {
    for (const auto& format : UltraCanvasSupportedFormats::GetByCategory(MediaFormatCategory::Audio))
        if (format.extension == extension) return format.canSave;
    return false;
}

// "load" or "save" -> the names UC_AUDIO_EXPECT gives for it
std::vector<std::string> Expected(const std::string& what) {
    std::vector<std::string> names;
    const std::string all = " " + GetEnvUtf8("UC_AUDIO_EXPECT") + " ";
    const size_t at = all.find(" " + what + "=");
    if (at == std::string::npos) return names;
    size_t from = at + what.size() + 2;
    const size_t end = all.find(' ', from);
    while (from < end) {
        const size_t to = std::min(all.find(',', from), end);
        if (to > from) names.push_back(all.substr(from, to - from));
        from = to + 1;
    }
    return names;
}

bool Contains(const std::vector<std::string>& names, const std::string& name) {
    for (const auto& n : names)
        if (n == name) return true;
    return false;
}

// Several threads ask at once, before anything else has: each has to see the
// whole list. The first call fills it, and asks the system's decoder on the way.
void TestFirstQueryFromManyThreads() {
    std::vector<size_t> counts(8, 0);
    std::vector<std::thread> threads;
    for (size_t& count : counts)
        threads.emplace_back([&count] { count = GetRegisteredMediaCodecs(MediaCodecKind::Audio).size(); });
    for (auto& thread : threads) thread.join();
    bool same = counts[0] > 0;
    for (size_t count : counts) same = same && count == counts[0];
    Check(same, "every thread sees the whole list", std::to_string(counts[0]) + " audio formats");
}

void TestFixtures(const fs::path& folder) {
    const std::vector<std::string> mustLoad = Expected("load");
    for (const auto& name : mustLoad) {
        bool known = false;
        for (const Fixture& fixture : kFixtures) known = known || name == fixture.name;
        if (!known) Check(false, "UC_AUDIO_EXPECT", "no sample file for \"" + name + "\"");
    }

    for (const Fixture& fixture : kFixtures) {
        const std::string path = PathToUtf8(folder / fixture.file);
        // .dts and .mod are names of other files too, and not in a list of names
        const auto codec = FindMediaCodecForFile(MediaCodecKind::Audio, path);
        const bool listed = fixture.ownExtension && (codec && codec->probeFile ? codec->canDecode : IsListed(fixture.name));
        const bool must = Contains(mustLoad, fixture.name);
        const auto start = std::chrono::steady_clock::now();
        const std::string wrong = WhatIsWrong(UCAudio::LoadFromFile(path), fixture);
        const std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
        // A reader that does not take the file's end for one held it up for 10 s
        if (wrong.empty())
            Check(took.count() < 8.0, std::string(fixture.name) + " is read at once", std::to_string(took.count()) + " s");
        if (must && fixture.ownExtension) Check(listed, std::string(fixture.name) + " is on the list");
        if (listed || must) {
            Check(wrong.empty(), std::string(fixture.name) + " decodes", wrong);
        } else if (fixture.ownExtension && !(fixture.rare && codec && codec->provider.empty() && !kGStreamer)) {
            Check(!wrong.empty(), std::string(fixture.name) + " is not on the list and does not decode",
                  wrong.empty() ? "it does" : std::string());
        } else {
            std::printf("     %s %s\n", fixture.name, wrong.empty() ? "decodes" : "does not decode here");
        }
        if (wrong.empty()) continue;

        // What does not open says why, in the player's error
        UltraCanvasAudioPlayer player;
        Check(!player.LoadFromFile(path) && !player.GetLastError().empty(),
              std::string(fixture.name) + " says why it does not open", player.GetLastError());
        Check(player.GetLastError().find(player.GetMissingPackage()) != std::string::npos,
              std::string(fixture.name) + " names the package to install", player.GetMissingPackage());
        Check(!player.GetMissingFormat().empty(), std::string(fixture.name) + " names the format", player.GetMissingFormat());
    }
}

// The names two of them share with text: a device tree's source, Go's go.mod
void TestOtherFilesOfThatName() {
    std::error_code ec;
    const fs::path here = fs::temp_directory_path(ec) / "uc-audio-decode-names";
    fs::create_directories(here, ec);
    const std::string text = "/dts-v1/;\n\n/ {\n\tmodel = \"a board\";\n};\n" + std::string(2000, '\n');
    for (const char* name : { "board.dts", "go.mod" }) {
        const std::string path = PathToUtf8(here / name);
        if (FILE* file = OpenFileUtf8(path, "wb")) {
            std::fwrite(text.data(), 1, text.size(), file);
            std::fclose(file);
        }
        Check(!IsMediaFileOfKind(MediaCodecKind::Audio, path), std::string("text called ") + name + " is not a sound");
    }
    fs::remove_all(here, ec);
}

void TestSaving() {
    for (const auto& name : Expected("save")) Check(SavesTo(name), name + " can be saved");
}

// The decoders of the three systems take the name three ways: a URL, a wide
// path, a path of bytes.
void TestFileNames(const fs::path& folder) {
    if (!IsListed("m4a")) return;
    std::error_code ec;
    const fs::path here = fs::temp_directory_path(ec) / PathFromUtf8("uc-audio-decode \xC3\xA4\xC3\xB6 #1 100%25");
    fs::create_directories(here, ec);
    const fs::path copy = here / PathFromUtf8("Stra\xC3\x9F" "e & \xD0\x9C\xD0\xB8\xD1\x80 #2 50% ?.m4a");
#ifdef _WIN32
    const fs::path target = here / PathFromUtf8("Stra\xC3\x9F" "e & \xD0\x9C\xD0\xB8\xD1\x80 #2 50%.m4a");  // no '?' there
#else
    const fs::path& target = copy;
#endif
    fs::copy_file(folder / kFixtures[0].file, target, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        Check(false, "a file with an unusual name", "could not be written: " + ec.message());
        return;
    }
    const std::string wrong = WhatIsWrong(UCAudio::LoadFromFile(PathToUtf8(target)), kFixtures[0]);
    Check(wrong.empty(), "a name with umlauts, Cyrillic, '#' and '%' opens", wrong);

    // A relative path too: Windows' reader wants a whole one
    const fs::path before = fs::current_path(ec);
    fs::current_path(here, ec);
    const std::string relative = WhatIsWrong(UCAudio::LoadFromFile(PathToUtf8(target.filename())), kFixtures[0]);
    fs::current_path(before, ec);
    Check(relative.empty(), "a relative path opens", relative);
    fs::remove_all(here, ec);
}

// Damaged files: an error, not a crash and not a wait. From eight threads at
// once: GStreamer lost the error now and then on a busy computer, and the
// window then stood still for ten seconds.
void TestDamaged(const fs::path& folder) {
    std::error_code ec;
    const fs::path here = fs::temp_directory_path(ec) / "uc-audio-decode-damaged";
    std::atomic<bool> all{true};
    std::array<double, 8> slowestOf{};
    std::vector<std::thread> threads;
    for (size_t number = 0; number < slowestOf.size(); ++number) {
        threads.emplace_back([&, number] {
            std::error_code error;
            const fs::path mine = here / std::to_string(number);
            fs::create_directories(mine, error);
            for (int round = 0; round < 4; ++round) {
                for (const Fixture& fixture : kFixtures) {
                    const fs::path copy = mine / fixture.file;
                    fs::copy_file(folder / fixture.file, copy, fs::copy_options::overwrite_existing, error);
                    const auto size = fs::file_size(copy, error);
                    for (const auto keep : { size / 2, static_cast<decltype(size)>(40), static_cast<decltype(size)>(0) }) {
                        fs::resize_file(copy, keep, error);
                        const auto start = std::chrono::steady_clock::now();
                        const auto audio = UCAudio::LoadFromFile(PathToUtf8(copy));
                        const std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
                        slowestOf[number] = std::max(slowestOf[number], took.count());
                        // A tracker module cut before the mark that ends it plays its whole pattern
                        if (audio && audio->GetInfo().durationSeconds > 2 * fixture.seconds + 0.2) all = false;
                    }
                }
            }
        });
    }
    for (std::thread& thread : threads) thread.join();
    const double slowest = *std::max_element(slowestOf.begin(), slowestOf.end());
    fs::remove_all(here, ec);
    Check(all, "cut-off files end without more sound than they had");
    char text[40];
    std::snprintf(text, sizeof text, "the slowest took %.2f s", slowest);
    Check(slowest < 5.0, "cut-off files are answered at once", text);
}

// The Linux packages and the SDK carry GStreamer's plugins beside the core,
// which names their folder in these while GStreamer starts. Left there, a
// program this one opens would look for its codecs in that folder too.
std::string GStreamerVariables() {
    std::string all;
    for (const char* name : { "GST_PLUGIN_SYSTEM_PATH_1_0", "GST_PLUGIN_SCANNER_1_0", "GST_REGISTRY_1_0" })
        all += std::string(name) + "=" + GetEnvUtf8(name) + " ";
    return all;
}

} // namespace

int main() {
    const fs::path folder = PathFromUtf8(UC_AUDIO_FIXTURES_DIR);
    const std::string variables = GStreamerVariables();
    TestFirstQueryFromManyThreads();
    for (const auto& codec : GetRegisteredMediaCodecs(MediaCodecKind::Audio))
        std::printf("     .%-5s load %s save %s  %s%s%s\n", codec.extension.c_str(), codec.canDecode ? "yes" : "no ",
                    codec.canEncode ? "yes" : "no ", codec.provider.c_str(), codec.notes.empty() ? "" : " - ",
                    codec.notes.c_str());
    if (!IsListed("wav")) {
        std::printf("SKIP: this build has no audio\n");
        return 0;
    }
    TestFixtures(folder);
    TestOtherFilesOfThatName();
    TestSaving();
    TestFileNames(folder);
    TestDamaged(folder);
    Check(GStreamerVariables() == variables, "the environment is as it was", GStreamerVariables());
    std::printf("%s (%d failed)\n", failures == 0 ? "All audio decode checks passed" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}

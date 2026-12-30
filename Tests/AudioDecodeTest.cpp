// Tests/AudioDecodeTest.cpp
// The list of audio formats UltraCanvas says it opens, held to real files: a
// format on it has to decode - right channels, length, pitch and level - and
// one that is not on it must not. The list is what the open dialogs offer, and
// a Linux without GStreamer's AAC plugin used to offer .m4a and fail on every
// one, while Windows and macOS had a decoder and did not use it.
//
// The files are Tests/fixtures/audio-tone* (make-audio-fixtures.sh): 440 Hz on
// the left, 880 Hz on the right, at half volume.
//
// UC_AUDIO_EXPECT names what this computer must open and save, whatever the
// list says, so a CI row notices a decoder that went missing:
//   UC_AUDIO_EXPECT="load=m4a,aac,alac,aiff save=opus"
// Headless. Exits non-zero on any failure.
// Version: 1.1.0 - the environment other programs inherit is as it was before;
//                  damaged files from eight threads at once
// Version: 1.0.0
// Last Modified: 2026-12-29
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

int failures = 0;

void Check(bool ok, const std::string& what, const std::string& detail = std::string()) {
    std::printf("%s %s%s%s\n", ok ? "PASS" : "FAIL", what.c_str(), detail.empty() ? "" : ": ", detail.c_str());
    std::fflush(stdout);
    if (!ok) ++failures;
}

struct Fixture {
    const char* file;
    const char* name;        // as UC_AUDIO_EXPECT and the list have it
    int rate;
    double seconds;
    // Apple Lossless shares .m4a with AAC, and a system may read one and not
    // the other; it is only held to UC_AUDIO_EXPECT
    bool ownExtension = true;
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
    if (info.channels != 2 || info.sampleRate != fixture.rate) {
        std::snprintf(text, sizeof text, "%d channels at %d Hz, want 2 at %d", info.channels, info.sampleRate,
                      fixture.rate);
        return text;
    }
    // Lossy codecs pad the start and the end
    if (std::fabs(info.durationSeconds - fixture.seconds) > 0.12) {
        std::snprintf(text, sizeof text, "%.3f s, want %.1f s", info.durationSeconds, fixture.seconds);
        return text;
    }
    const double left = Loudness(*audio, 0, 440.0), right = Loudness(*audio, 1, 880.0);
    const double leftWrong = Loudness(*audio, 0, 880.0), rightWrong = Loudness(*audio, 1, 440.0);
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
        const bool listed = fixture.ownExtension && IsListed(fixture.name);
        const bool must = Contains(mustLoad, fixture.name);
        const std::string wrong = WhatIsWrong(UCAudio::LoadFromFile(path), fixture);
        if (must && fixture.ownExtension) Check(listed, std::string(fixture.name) + " is on the list");
        if (listed || must) {
            Check(wrong.empty(), std::string(fixture.name) + " decodes", wrong);
        } else if (fixture.ownExtension) {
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
    }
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
                        if (audio && audio->GetInfo().durationSeconds > fixture.seconds + 0.2) all = false;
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
    TestSaving();
    TestFileNames(folder);
    TestDamaged(folder);
    Check(GStreamerVariables() == variables, "the environment is as it was", GStreamerVariables());
    std::printf("%s (%d failed)\n", failures == 0 ? "All audio decode checks passed" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}

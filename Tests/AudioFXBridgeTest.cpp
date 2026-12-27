// Tests/AudioFXBridgeTest.cpp
// UltraCanvasAudioFXBridge: the framework's sound (UCAudio) to an AudioFX
// buffer and back in every sample type, sound files read and written under a
// name in Thai with an emoji, and the envelope handed to the waveform element.
//
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraCanvasAudioFXBridge.h"
#include "UltraCanvasAudioDevices.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasWaveformElement.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

static int g_failures = 0;

static void Check(bool ok, const std::string& what) {
    if (ok) return;
    ++g_failures;
    std::printf("FAIL: %s\n", what.c_str());
}

static AudioFXBuffer Ramp() {
    // Stereo, from full scale down to full scale up, the right channel inverted.
    AudioFXBuffer buffer{ 48000, 2, {} };
    for (int i = -1000; i < 1000; ++i) {
        buffer.samples.push_back(static_cast<float>(i) / 1000.0f);
        buffer.samples.push_back(static_cast<float>(-i) / 1000.0f);
    }
    return buffer;
}

static void TestSampleTypes() {
    const AudioFXBuffer source = Ramp();
    struct Case { AudioSampleType type; const char* name; double step; } cases[] = {
        { AudioSampleType::PCM_S16, "16 bit", 1.0 / 32768.0 },
        { AudioSampleType::PCM_S24, "24 bit", 1.0 / 8388608.0 },
        { AudioSampleType::PCM_S32, "32 bit", 1.0 / 16777216.0 },   // a float's own precision
        { AudioSampleType::PCM_F32, "float", 0.0 },
    };
    for (const Case& c : cases) {
        const std::string name = c.name;
        const std::shared_ptr<UCAudio> audio = AudioFX_ToAudio(source, c.type);
        Check(audio && audio->IsValid(), name + ": a sound comes out");
        if (!audio) continue;
        const AudioBufferInfo& info = audio->GetInfo();
        Check(info.sampleRate == 48000 && info.channels == 2 && info.frameCount == 2000 &&
              info.sampleType == c.type && audio->GetDataSize() == info.TotalBytes(), name + ": described as it is");
        Check(std::fabs(audio->GetDuration() - 2000.0 / 48000.0) < 1e-9, name + ": with its duration");

        AudioFXBuffer back;
        Check(static_cast<bool>(AudioFX_FromAudio(*audio, back)), name + ": and goes back in");
        Check(back.sampleRate == 48000 && back.channels == 2 && back.samples.size() == source.samples.size(),
              name + ": in the same shape");
        double worst = 0.0;
        for (size_t i = 0; i < back.samples.size() && i < source.samples.size(); ++i)
            worst = std::max(worst, static_cast<double>(std::fabs(back.samples[i] - source.samples[i])));
        Check(worst <= c.step, name + ": within one step of the original");   // +1.0 is one step past the top

        // Out and in again: what no effect touched must not drift.
        const std::shared_ptr<UCAudio> again = AudioFX_ToAudio(back, c.type);
        Check(again && again->GetDataSize() == audio->GetDataSize() &&
              std::memcmp(again->GetData(), audio->GetData(), audio->GetDataSize()) == 0,
              name + ": the second round changes no byte");
    }

    // Louder than full scale: clipped in an integer type, never wrapped round
    // to the other sign; kept in float.
    const AudioFXBuffer loud{ 44100, 1, { 2.0f, -2.0f, std::nanf(""), 0.5f } };
    for (AudioSampleType type : { AudioSampleType::PCM_S16, AudioSampleType::PCM_S24, AudioSampleType::PCM_S32 }) {
        AudioFXBuffer clipped;
        AudioFX_FromAudio(*AudioFX_ToAudio(loud, type), clipped);
        Check(clipped.samples.size() == 4 && clipped.samples[0] > 0.99f && clipped.samples[0] <= 1.0f &&
              clipped.samples[1] == -1.0f && clipped.samples[2] == 0.0f && clipped.samples[3] == 0.5f,
              "louder than full scale is clipped");
    }
    AudioFXBuffer kept;
    AudioFX_FromAudio(*AudioFX_ToAudio(loud, AudioSampleType::PCM_F32), kept);
    Check(kept.samples.size() == 4 && kept.samples[0] == 2.0f && kept.samples[1] == -2.0f, "float keeps it");
}

static void TestWrongDescriptions() {
    AudioFXBuffer buffer = Ramp();
    const std::vector<float> before = buffer.samples;
    Check(AudioFX_FromAudio(UCAudio(), buffer).code == AudioFXResultCode::EmptyBuffer && buffer.samples == before,
          "an empty sound is refused and the buffer kept");
    Check(AudioFX_ToAudio(AudioFXBuffer()) == nullptr, "an empty buffer gives no sound");

    // More frames announced than there are bytes: only what is there is read.
    AudioBufferInfo info;
    info.sampleRate = 44100;
    info.channels = 2;
    info.sampleType = AudioSampleType::PCM_S16;
    info.frameCount = 1000000;
    const int16_t pcm[] = { 100, -100, 200, -200, 300 };
    Check(AudioFX_FromAudio(*UCAudio::FromRawPCM(pcm, sizeof(pcm), info), buffer) && buffer.GetFrameCount() == 2,
          "a sound is read no further than it goes");
    info.channels = 0;
    Check(!AudioFX_FromAudio(*UCAudio::FromRawPCM(pcm, sizeof(pcm), info), buffer), "a sound of no channels is refused");
}

static void TestFiles() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "ultracanvas-audiofx-test";
    std::error_code error;
    fs::remove_all(folder, error);
    fs::create_directories(folder, error);
    const std::string path = PathToUtf8(folder / PathFromUtf8("เสียง 🎵 é.wav"));

    AudioFXBuffer buffer;
    if (!UltraCanvasAudioDevices::IsAvailable()) {
        std::printf("SKIP: this build has no audio backend, files are not read or written\n");
        Check(!AudioFX_Load(path, buffer), "loading says so");
        fs::remove_all(folder, error);
        return;
    }
    const AudioFXBuffer source = Ramp();
    const AudioFXResult saved = AudioFX_Save(source, path);
    Check(saved && fs::exists(PathFromUtf8(path)), "a WAV is written: " + saved.message);
    const AudioFXResult loaded = AudioFX_Load(path, buffer);
    Check(static_cast<bool>(loaded), "and read: " + loaded.message);
    Check(buffer.sampleRate == 48000 && buffer.channels == 2 && buffer.GetFrameCount() == source.GetFrameCount(),
          "in the shape it had");
    double worst = 1.0;
    if (buffer.samples.size() == source.samples.size()) {
        worst = 0.0;
        for (size_t i = 0; i < buffer.samples.size(); ++i)
            worst = std::max(worst, static_cast<double>(std::fabs(buffer.samples[i] - source.samples[i])));
    }
    Check(worst <= 1.0 / 32768.0, "with the sound it had");

    Check(AudioFX_Load(PathToUtf8(folder / "missing.wav"), buffer).code == AudioFXResultCode::IoError &&
          buffer.samples.size() == source.samples.size(), "a missing file is refused and the buffer kept");
    Check(AudioFX_Save(source, PathToUtf8(folder / "sound.xyz")).code == AudioFXResultCode::NotSupported,
          "a type nobody writes is refused as that");
    Check(AudioFX_Save(source, PathToUtf8(folder / "no such folder" / "a.wav")).code == AudioFXResultCode::IoError,
          "a folder that is not there is refused as that");
    Check(AudioFX_Save(AudioFXBuffer(), path).code == AudioFXResultCode::EmptyBuffer, "no sound is not saved");
    fs::remove_all(folder, error);
}

static void TestWaveformElement() {
    AudioFXWaveformData waveform;
    AudioFX_GetWaveform(Ramp(), waveform, 50);
    auto element = std::make_shared<UltraCanvasWaveformElement>("Wave", 0, 0, 200, 80);
    element->SetFromAudioFX(waveform);
    const WaveformChannelData& shown = element->GetData();
    Check(shown.maxValues == waveform.maxValues && shown.minValues == waveform.minValues &&
          shown.rmsValues == waveform.rmsValues && shown.totalBlocks == 50 && shown.samplesPerBlock == 40 &&
          shown.duration == waveform.duration, "the waveform element takes the envelope as it is");
}

int main() {
    TestSampleTypes();
    TestWrongDescriptions();
    TestFiles();
    TestWaveformElement();
    std::printf("=== %s ===\n", g_failures == 0 ? "all tests passed" : "FAILURES");
    return g_failures == 0 ? 0 : 1;
}

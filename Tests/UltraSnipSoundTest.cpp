// Tests/UltraSnipSoundTest.cpp
// The sound of an UltraSnip recording without a device: how SoundMixer lays
// the chunks of the computer's sound and the microphone along the
// recording's clock - joined where the system delivers late, a pause where a
// source paused, set right where a sound card runs off the clock - and what
// is handed on for the file.
// Author: UltraCanvas Framework / ULTRA OS

#include "../Apps/UltraSnip/ui/UltraSnipSound.h"

#include <cmath>
#include <cstdio>
#include <vector>

using UltraSnip::SoundMixer;

namespace {
int g_failures = 0;

void Check(bool condition, const char* what) {
    std::printf("  %s  %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition) ++g_failures;
}

constexpr int kRate = SoundMixer::kSampleRate;
constexpr size_t kChunk = 480;      // 10 ms

std::vector<float> Level(float value, size_t frames = kChunk) {
    return std::vector<float>(frames * SoundMixer::kChannels, value);
}

// `count` chunks of `value`, heard from `from` on, each arriving as it ends
void Play(SoundMixer& mixer, int source, float value, double from, int count, double late = 0.0) {
    const auto chunk = Level(value);
    for (int i = 0; i < count; ++i)
        mixer.Add(source, chunk.data(), kChunk, from + (i + 1) * 0.01 + late);
}

// The first and the last frame that is not silent, and how many silent ones lie between
struct Heard { long first = -1, last = -1, holes = 0; };
Heard Look(const std::vector<float>& sound) {
    Heard h;
    long silent = 0;
    for (size_t i = 0; i < sound.size() / SoundMixer::kChannels; ++i) {
        if (sound[i * SoundMixer::kChannels] == 0.0f) {
            ++silent;
            continue;
        }
        if (h.first < 0) h.first = static_cast<long>(i);
        else h.holes += silent;
        silent = 0;
        h.last = static_cast<long>(i);
    }
    return h;
}

std::vector<float> TakeAll(SoundMixer& mixer, double until) {
    std::vector<float> out;
    double at = 0.0;
    mixer.Take(until, out, at);
    return out;
}
bool Near(float a, float b) { return std::fabs(a - b) < 1e-5f; }
} // namespace

int main() {
    // ---- two sources on one another ----
    {
        SoundMixer mixer(2);
        Play(mixer, 0, 0.25f, 0.0, 100);
        Play(mixer, 1, 0.5f, 0.5, 50);
        std::vector<float> out;
        double at = -1.0;
        Check(mixer.Take(1.0, out, at), "Take: there is something to take");
        Check(at == 0.0 && out.size() == static_cast<size_t>(kRate) * 2, "Take: from the beginning, one second");
        Check(Near(out[0], 0.25f) && Near(out[2 * (kRate / 2 - 1)], 0.25f), "the first source alone");
        Check(Near(out[2 * (kRate / 2)], 0.75f) && Near(out.back(), 0.75f), "both together");
        Check(!mixer.Take(1.0, out, at) && out.empty(), "Take: nothing twice");
        Check(mixer.Take(1.25, out, at) && at == 1.0 && Near(out[0], 0.0f) && out.size() == static_cast<size_t>(kRate) / 2,
              "Take: silence where no source had anything");
    }
    // ---- too loud together ----
    {
        SoundMixer mixer(2);
        Play(mixer, 0, 0.8f, 0.0, 10);
        Play(mixer, 1, 0.8f, 0.0, 10);
        const auto out = TakeAll(mixer, 0.1);
        Check(Near(out[0], 1.0f), "two loud sources stop at full scale");
    }
    // ---- a busy system: nothing for 150 ms, then all of it at once ----
    {
        SoundMixer mixer(1);
        Play(mixer, 0, 0.5f, 0.0, 50);
        const auto chunk = Level(0.5f);
        for (int i = 0; i < 15; ++i) mixer.Add(0, chunk.data(), kChunk, 0.65);
        Play(mixer, 0, 0.5f, 0.65, 200);
        const Heard h = Look(TakeAll(mixer, 2.65));
        Check(h.first == 0 && h.holes == 0 && h.last == static_cast<long>(2.65 * kRate) - 1,
              "chunks that come late and together are joined without a hole");
    }
    // ---- a source that pauses (nothing plays) ----
    {
        SoundMixer mixer(1);
        Play(mixer, 0, 0.5f, 0.0, 50);
        Play(mixer, 0, 0.5f, 2.0, 50);
        const Heard h = Look(TakeAll(mixer, 3.0));
        Check(std::labs(h.holes - static_cast<long>(1.5 * kRate)) <= 1, "a pause of the source is a pause in the recording");
        Check(std::labs(h.last - (static_cast<long>(2.5 * kRate) - 1)) <= 1, "and what follows is where it was heard");
    }
    // ---- a sound card that runs off the clock, both ways ----
    for (const double speed : {1.001, 0.999}) {
        SoundMixer mixer(1);
        const auto chunk = Level(0.5f);
        double worst = 0.0;
        // a ten minutes' recording; the last chunk of each second has the level 1
        const auto mark = Level(1.0f);
        std::vector<float> all;
        for (int i = 0; i < 60000; ++i) {
            const double arrived = (i + 1) * 0.01 * speed;
            mixer.Add(0, i % 100 == 99 ? mark.data() : chunk.data(), kChunk, arrived);
            if (i % 100 == 99) {
                // where the mark begins, against where it was heard
                std::vector<float> out;
                double at = 0.0;
                mixer.Take(arrived + 0.2, out, at);
                for (size_t f = 0; f < out.size() / 2; ++f) {
                    if (out[f * 2] < 0.9f) continue;
                    worst = std::max(worst, std::fabs(at + static_cast<double>(f) / kRate - (arrived - 0.01)));
                    break;
                }
            }
        }
        Check(worst > 0.0 && worst < SoundMixer::kDriftSeconds + 0.01,
              speed > 1.0 ? "a slow sound card stays with the picture" : "a fast sound card stays with the picture");
    }
    // ---- a chunk for a time that is in the file already ----
    {
        SoundMixer mixer(2);
        Play(mixer, 0, 0.5f, 0.0, 100);
        TakeAll(mixer, 1.0);
        Play(mixer, 1, 0.5f, 0.9, 20);       // half of it too late
        std::vector<float> out;
        double at = 0.0;
        mixer.Take(1.2, out, at);
        const Heard h = Look(out);
        Check(at == 1.0 && h.first == 0 && std::labs(h.last - (static_cast<long>(0.1 * kRate) - 1)) <= 1,
              "what comes too late is left out, the rest keeps its place");
    }
    // ---- a source switched off and on again while the recording runs ----
    {
        // The break is shorter than a pause of the source (kPauseSeconds):
        // opened anew, it is still heard where it belongs
        SoundMixer mixer(2);
        Play(mixer, 0, 0.5f, 0.0, 100);
        Play(mixer, 1, 0.25f, 0.0, 200);
        mixer.Restart(0);
        Play(mixer, 0, 0.5f, 1.2, 80);
        const auto out = TakeAll(mixer, 2.0);
        const auto at = [&out](double seconds) { return out[static_cast<size_t>(seconds * kRate) * SoundMixer::kChannels]; };
        Check(Near(at(0.99), 0.75f) && Near(at(1.01), 0.25f) && Near(at(1.19), 0.25f) && Near(at(1.21), 0.75f),
              "switched off and on again: silent for just that long, the other source untouched");
        mixer.Restart(7);
        mixer.Restart(-1);
        Check(mixer.LastHeard(0) > 1.9, "Restart: a source there is not is nothing, and what was heard stays known");
    }
    // ---- a source switched on for the first time in the middle ----
    {
        SoundMixer mixer(2);
        std::vector<float> out;
        double at = -1.0;
        Check(mixer.Take(5.0, out, at) && Look(out).first < 0, "nothing switched on: a silent track");
        mixer.Restart(1);
        Play(mixer, 1, 0.5f, 4.95, 100);     // its first chunks were heard before it was switched on
        mixer.Take(6.0, out, at);
        const Heard h = Look(out);
        Check(at == 5.0 && h.first == 0 && h.holes == 0 && std::labs(h.last - (static_cast<long>(0.95 * kRate) - 1)) <= 1,
              "and then the sound from there on");
    }
    // ---- when a source was heard last ----
    {
        SoundMixer mixer(2);
        Check(mixer.LastHeard(0) < 0.0, "LastHeard: never");
        Play(mixer, 0, 0.5f, 0.0, 100);
        Check(std::fabs(mixer.LastHeard(0) - 1.0) < 1e-9 && mixer.LastHeard(1) < 0.0, "LastHeard: each source its own");
        mixer.Add(7, nullptr, 0, 2.0);
        Check(mixer.LastHeard(7) < 0.0, "a source there is not");
    }

    std::printf("\n%s\n", g_failures == 0 ? "All UltraSnipSound checks passed" : "Some UltraSnipSound checks FAILED");
    return g_failures == 0 ? 0 : 1;
}

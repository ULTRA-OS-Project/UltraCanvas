// Apps/DemoApp/UltraCanvasAudioFXExamples.cpp
// AudioFX module demo page. A horizontal tab bar splits the module into
// three views (same structure as the PixelFX / FileLoader demos):
//   * Overview  – the short intro, the architecture diagram and a Markdown
//                 table of the effect categories exposed by the playground.
//   * Details   – the full README documentation.
//   * Examples  – a live playground: pick a sample track (the_mountain-
//                 cinematic-489998.mp3 by default) or upload a custom one,
//                 choose an effect from the category tree in the middle, tune
//                 its options on the right and hear / see the processed result
//                 in the waveform + player on the left.
// Version: 1.6.0 - gate, tempo; says that it is working before a slow effect
// Version: 1.5.0 - noise reduction, loudness: matched to a target, and shown for
//                  what is heard
// Version: 1.4.0 - limiter, treble boost, equalizer and graphic equalizer
// Version: 1.3.0 - the playground runs the AudioFX module (AudioFX/AudioFX.h)
//                  instead of effects of its own
// Version: 1.2.0 - the shared page look (UltraCanvasDemoPageKit): title and
//                  description above the tabs in a card that fills the area;
//                  the playground's texts wrap and none has a fixed size
// Version: 1.1.0 - the sample tracks are the sound types FileLoader reads
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasDemo.h"
#include "UltraCanvasDemoPageKit.h"

#include "UltraCanvasContainer.h"
#include "UltraCanvasTabbedContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasWaveformElement.h"
#include "UltraCanvasAudioPlayerElement.h"
#include "UltraCanvasAudioDevices.h"
#include "UltraCanvasAudio.h"
#include "UltraCanvasAudioFXBridge.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasConfig.h"   // GetResourcesDir
#include "UltraCanvasUtils.h"    // NormalizePath, LoadFile
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>
#include "UltraCanvasPathUtf8.h"

namespace UltraCanvas {

namespace {

    // ===== EFFECT MODEL =====
    // One adjustable parameter of an effect, rendered as a slider.
    struct EffectParam {
        std::string label;
        float minValue;
        float maxValue;
        float defValue;
        float step;
    };

    // One effect of the AudioFX module: its parameters plus the call. `apply`
    // changes the buffer in place and receives the current slider values (same
    // order as `params`).
    struct Effect {
        std::string id;
        std::string name;
        std::string description;
        std::vector<EffectParam> params;
        std::function<AudioFXResult(AudioFXBuffer&, const std::vector<float>&)> apply;
    };

    struct EffectCategory {
        std::string id;
        std::string name;
        std::vector<Effect> effects;
    };

    // The sample tracks have no noise of their own to take out: this adds some
    // (white noise at a mean level of `hissDb`), learns it from a second of the
    // same, as from a quiet moment of a recording, and takes it out.
    AudioFXResult AddAndRemoveHiss(AudioFXBuffer& buffer, float hissDb, float reductionDb, float sensitivityDb) {
        std::minstd_rand random(1);
        std::normal_distribution<float> hiss(0.0f, std::pow(10.0f, hissDb / 20.0f));
        AudioFXBuffer alone{ buffer.sampleRate, buffer.channels, {} };
        alone.samples.resize(static_cast<size_t>(buffer.sampleRate) * static_cast<size_t>(buffer.channels));
        for (float& sample : alone.samples) sample = hiss(random);
        AudioFXNoiseProfile profile;
        if (AudioFXResult learnt = AudioFX_LearnNoise(alone, 0.0f, 1.0f, profile); !learnt) return learnt;
        for (float& sample : buffer.samples) sample += hiss(random);
        return AudioFX_ReduceNoise(buffer, profile, { .reductionDb = reductionDb, .sensitivityDb = sensitivityDb });
    }

    // The effects offered by the playground, grouped the same way as the
    // AudioFX operation families (Dynamics, Filters, Delay, Modulation, …).
    // Built once, on the first call (the playground keeps pointers into it),
    // so the names are in the language of that moment.
    const std::vector<EffectCategory>& EffectCategories() {
        static const std::vector<EffectCategory> categories = {
            { "dynamics", Tr("Volume & dynamics"), {
                { "gain", Tr("Gain"), Tr("Amplifies or attenuates the signal by the chosen amount (AudioFX_Gain)."),
                  { { Tr("Gain dB"), -24.0f, 24.0f, 6.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_Gain(b, p[0]); } },
                { "normalize", Tr("Normalize"), Tr("Scales the track so its peak hits the target level (AudioFX_Normalize)."),
                  { { Tr("Peak dBFS"), -12.0f, 0.0f, -3.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_Normalize(b, p[0]); } },
                { "compress", Tr("Compressor"), Tr("Reduces dynamic range above the threshold with auto makeup gain (AudioFX_Compress)."),
                  { { Tr("Threshold dB"), -60.0f, 0.0f, -24.0f, 1.0f },
                    { Tr("Ratio"), 1.0f, 20.0f, 4.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_Compress(b, { .thresholdDb = p[0], .ratio = p[1] }); } },
                { "limit", Tr("Limiter"), Tr("Turns the volume down around the peaks, so that nothing is louder than the ceiling (AudioFX_Limit)."),
                  { { Tr("Gain dB"), 0.0f, 24.0f, 12.0f, 0.5f },
                    { Tr("Ceiling dB"), -24.0f, 0.0f, -1.0f, 0.5f },
                    { Tr("Release ms"), 1.0f, 1000.0f, 100.0f, 1.0f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_Limit(b, { .ceilingDb = p[1], .gainDb = p[0], .releaseMs = p[2] }); } },
                { "loudness", Tr("Match loudness"), Tr("Brings the track to a loudness as the ear hears it, the way streaming services do (AudioFX_NormalizeLoudness)."),
                  { { Tr("Target LUFS"), -40.0f, -6.0f, -16.0f, 0.5f },
                    { Tr("Highest peak dB"), -12.0f, 0.0f, -1.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_NormalizeLoudness(b, p[0], p[1]); } },
                { "gate", Tr("Gate"), Tr("Turns the pauses down: what stays below the threshold gets quieter, what is between is untouched (AudioFX_Gate)."),
                  { { Tr("Threshold dB"), -60.0f, 0.0f, -30.0f, 1.0f },
                    { Tr("Reduction dB"), 0.0f, 80.0f, 60.0f, 1.0f },
                    { Tr("Hold ms"), 0.0f, 1000.0f, 100.0f, 10.0f },
                    { Tr("Release ms"), 0.0f, 1000.0f, 200.0f, 10.0f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) {
                      return AudioFX_Gate(b, { .thresholdDb = p[0], .reductionDb = p[1], .holdMs = p[2], .releaseMs = p[3] }); } },
                { "fadein", Tr("Fade in"), Tr("Ramps the volume up from silence at the start (AudioFX_FadeIn)."),
                  { { Tr("Seconds"), 0.5f, 15.0f, 4.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_FadeIn(b, p[0]); } },
                { "fadeout", Tr("Fade out"), Tr("Ramps the volume down to silence at the end (AudioFX_FadeOut)."),
                  { { Tr("Seconds"), 0.5f, 15.0f, 4.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_FadeOut(b, p[0]); } },
            } },
            { "filters", Tr("Filters & EQ"), {
                { "lowpass", Tr("Low-pass"), Tr("Keeps frequencies below the cutoff — muffles the highs (AudioFX_LowPass)."),
                  { { Tr("Cutoff Hz"), 200.0f, 15000.0f, 1200.0f, 50.0f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_LowPass(b, p[0]); } },
                { "highpass", Tr("High-pass"), Tr("Keeps frequencies above the cutoff — thins out the lows (AudioFX_HighPass)."),
                  { { Tr("Cutoff Hz"), 40.0f, 8000.0f, 800.0f, 20.0f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_HighPass(b, p[0]); } },
                { "bandpass", Tr("Band-pass"), Tr("Isolates a frequency band — classic telephone / radio voicing (AudioFX_BandPass)."),
                  { { Tr("Centre Hz"), 100.0f, 8000.0f, 1000.0f, 50.0f },
                    { "Q", 0.5f, 8.0f, 2.0f, 0.1f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_BandPass(b, p[0], p[1]); } },
                { "bassboost", Tr("Bass boost"), Tr("Low-shelf filter at 200 Hz that lifts the low end (AudioFX_LowShelf)."),
                  { { Tr("Boost dB"), 0.0f, 18.0f, 9.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_LowShelf(b, 200.0f, p[0]); } },
                { "trebleboost", Tr("Treble boost"), Tr("High-shelf filter at 4 kHz that lifts the treble (AudioFX_HighShelf)."),
                  { { Tr("Boost dB"), 0.0f, 18.0f, 9.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_HighShelf(b, 4000.0f, p[0]); } },
                { "equalizer", Tr("Equalizer"), Tr("Bass, a band in the middle and treble, each louder or quieter (AudioFX_Equalize)."),
                  { { Tr("Bass dB"), -18.0f, 18.0f, 6.0f, 0.5f },
                    { Tr("Middle dB"), -18.0f, 18.0f, -6.0f, 0.5f },
                    { Tr("Centre Hz"), 200.0f, 5000.0f, 800.0f, 50.0f },
                    { "Q", 0.3f, 8.0f, 1.0f, 0.1f },
                    { Tr("Treble dB"), -18.0f, 18.0f, 4.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) {
                      return AudioFX_Equalize(b, { { AudioFXBandType::LowShelf, 120.0f, p[0] },
                                                   { AudioFXBandType::Peak, p[2], p[1], p[3] },
                                                   { AudioFXBandType::HighShelf, 6000.0f, p[4] } }); } },
                { "graphicequalizer", Tr("Graphic equalizer"), Tr("Ten bands an octave apart, each with a slider of its own (AudioFX_GraphicEqualizer)."),
                  { { "31 Hz", -18.0f, 18.0f, 6.0f, 0.5f },  { "62 Hz", -18.0f, 18.0f, 6.0f, 0.5f },
                    { "125 Hz", -18.0f, 18.0f, 4.0f, 0.5f }, { "250 Hz", -18.0f, 18.0f, 0.0f, 0.5f },
                    { "500 Hz", -18.0f, 18.0f, -3.0f, 0.5f }, { "1 kHz", -18.0f, 18.0f, -3.0f, 0.5f },
                    { "2 kHz", -18.0f, 18.0f, 0.0f, 0.5f },  { "4 kHz", -18.0f, 18.0f, 3.0f, 0.5f },
                    { "8 kHz", -18.0f, 18.0f, 5.0f, 0.5f },  { "16 kHz", -18.0f, 18.0f, 6.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) {
                      std::array<float, AudioFXGraphicBandsHz.size()> gains{};
                      std::copy(p.begin(), p.end(), gains.begin());
                      return AudioFX_GraphicEqualizer(b, gains); } },
            } },
            { "cleanup", Tr("Clean-up"), {
                { "denoise", Tr("Noise reduction"), Tr("Finds steady noise in a recording, such as hiss or a fan, and makes it quieter; best for speech (AudioFX_ReduceNoise)."),
                  { { Tr("Reduction dB"), 0.0f, 40.0f, 12.0f, 1.0f },
                    { Tr("Sensitivity dB"), -10.0f, 10.0f, 0.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) {
                      return AudioFX_ReduceNoise(b, { .reductionDb = p[0], .sensitivityDb = p[1] }); } },
                { "hiss", Tr("Hiss test"), Tr("Adds hiss to the track, learns how it sounds and takes it out again; with a reduction of 0 the hiss stays (AudioFX_LearnNoise)."),
                  { { Tr("Added hiss dB"), -60.0f, -20.0f, -36.0f, 1.0f },
                    { Tr("Reduction dB"), 0.0f, 40.0f, 18.0f, 1.0f },
                    { Tr("Sensitivity dB"), -10.0f, 10.0f, 0.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AddAndRemoveHiss(b, p[0], p[1], p[2]); } },
            } },
            { "delay", Tr("Delay & reverb"), {
                { "echo", Tr("Echo"), Tr("Repeats the signal after a delay with adjustable feedback (AudioFX_Delay)."),
                  { { Tr("Delay ms"), 50.0f, 1000.0f, 350.0f, 10.0f },
                    { Tr("Feedback"), 0.0f, 0.9f, 0.45f, 0.05f },
                    { Tr("Mix"), 0.0f, 1.0f, 0.5f, 0.05f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_Delay(b, { .delayMs = p[0], .feedback = p[1], .mix = p[2] }); } },
                { "reverb", Tr("Reverb"), Tr("Schroeder comb/all-pass network that adds room ambience (AudioFX_Reverb)."),
                  { { Tr("Room size"), 0.0f, 1.0f, 0.6f, 0.05f },
                    { Tr("Mix"), 0.0f, 1.0f, 0.35f, 0.05f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_Reverb(b, { .roomSize = p[0], .mix = p[1] }); } },
            } },
            { "modulation", Tr("Modulation"), {
                { "tremolo", Tr("Tremolo"), Tr("Modulates the volume with a low-frequency oscillator (AudioFX_Tremolo)."),
                  { { Tr("Rate Hz"), 0.5f, 20.0f, 5.0f, 0.5f },
                    { Tr("Depth"), 0.0f, 1.0f, 0.8f, 0.05f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_Tremolo(b, p[0], p[1]); } },
                { "flanger", Tr("Flanger"), Tr("Mixes in a copy through a slowly sweeping short delay (AudioFX_Flanger)."),
                  { { Tr("Rate Hz"), 0.1f, 5.0f, 0.5f, 0.1f },
                    { Tr("Depth ms"), 0.5f, 5.0f, 2.0f, 0.25f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_Flanger(b, p[0], p[1]); } },
                { "vibrato", Tr("Vibrato"), Tr("Periodically bends the pitch via a modulated delay line (AudioFX_Vibrato)."),
                  { { Tr("Rate Hz"), 0.5f, 10.0f, 5.0f, 0.5f },
                    { Tr("Depth ms"), 0.5f, 8.0f, 3.0f, 0.25f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_Vibrato(b, p[0], p[1]); } },
            } },
            { "distortion", Tr("Distortion & lo-fi"), {
                { "overdrive", Tr("Overdrive"), Tr("Soft-clips the waveform with a tanh curve for warm saturation (AudioFX_Saturation)."),
                  { { Tr("Drive"), 1.0f, 20.0f, 6.0f, 0.5f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_Saturation(b, p[0]); } },
                { "bitcrush", Tr("Bit crush"), Tr("Reduces bit depth and sample rate for retro digital grit (AudioFX_BitCrush)."),
                  { { Tr("Bits"), 2.0f, 16.0f, 6.0f, 1.0f },
                    { Tr("Downsample"), 1.0f, 16.0f, 4.0f, 1.0f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_BitCrush(b, static_cast<int>(p[0]), static_cast<int>(p[1])); } },
            } },
            { "timepitch", Tr("Time & pitch"), {
                { "speed", Tr("Speed"), Tr("Tape-style resampling — tempo and pitch shift together (AudioFX_ChangeSpeed)."),
                  { { Tr("Factor"), 0.25f, 3.0f, 1.5f, 0.05f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) { return AudioFX_ChangeSpeed(b, p[0]); } },
                { "tempo", Tr("Tempo"), Tr("Faster or slower at the same pitch — time stretching (AudioFX_ChangeTempo)."),
                  { { Tr("Factor"), 0.5f, 2.0f, 1.25f, 0.05f } },
                  [](AudioFXBuffer& b, const std::vector<float>& p) {
                      AudioFXResult result = AudioFX_ChangeTempo(b, p[0]);
                      // The peaks of a loud track end up higher, and the player would cut them off.
                      return result && p[0] != 1.0f ? AudioFX_Limit(b, { .ceilingDb = 0.0f }) : result; } },
                { "reverse", Tr("Reverse"), Tr("Plays the track backwards (AudioFX_Reverse)."), {},
                  [](AudioFXBuffer& b, const std::vector<float>&) { return AudioFX_Reverse(b); } },
            } },
        };
        return categories;
    }

    const Effect* FindEffect(const std::string& id) {
        for (const auto& cat : EffectCategories())
            for (const auto& fx : cat.effects)
                if (fx.id == id) return &fx;
        return nullptr;
    }

    // ===== PLAYGROUND STATE =====
    // Shared by every callback of the Examples tab.
    struct PlaygroundState {
        std::string audioPath;
        AudioFXBuffer original;
        std::string originalLoudness;   // DescribeLoudness of it
        const Effect* effect = nullptr;
        std::vector<float> params;
        TimerId waiting = InvalidTimerId;   // the effect is about to run
    };

    // Longest stretch of audio the playground processes. Every slider tick
    // re-runs the effect over the whole buffer, so very long uploads are
    // truncated to keep the sliders responsive.
    constexpr double kMaxProcessingSeconds = 240.0;

    std::string FormatParamValue(float value) {
        // At most two places, the zeros dropped, the comma or point of the
        // person's language.
        return UltraLocalisation::FormatNumber(std::round(value * 100.0) / 100.0);
    }

    // How loud a sound is to the ear, in the units of an audio program.
    std::string DescribeLoudness(const AudioFXBuffer& audio) {
        AudioFXLoudness loudness;
        AudioFX_MeasureLoudness(audio, loudness);
        auto tenths = [](float value) { return UltraLocalisation::FormatNumber(value, 1); };
        return TrF("Loudness {0} LUFS, range {1} LU, true peak {2} dB", tenths(loudness.integratedLufs),
                   tenths(loudness.rangeLu), tenths(loudness.truePeakDb));
    }

    std::string FormatDuration(double seconds) {
        int total = static_cast<int>(seconds + 0.5);
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%d:%02d", total / 60, total % 60);
        return buf;
    }

    // Sound this build decodes (FileLoader's list): what the sample
    // dropdown lists from media/audios.
    bool IsSampleAudioExtension(std::string ext) {
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        static const std::vector<std::string> exts =
            UltraCanvasFileLoader::GetSupportedLoadExtensions(MediaFormatCategory::Audio);
        return std::find(exts.begin(), exts.end(), ext) != exts.end();
    }

    // All audio files in media/audios, sorted by name — the dropdown content.
    std::vector<std::string> CollectSampleTracks(const std::string& dir) {
        std::vector<std::string> names;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(UltraCanvas::PathFromUtf8(dir), ec)) {
            if (!entry.is_regular_file()) continue;
            std::string ext = PathToUtf8(entry.path().extension());
            if (!ext.empty()) ext.erase(0, 1);
            if (IsSampleAudioExtension(ext)) names.push_back(PathToUtf8(entry.path().filename()));
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    // ---- Overview tab: intro + diagram + playground category summary. ----
    std::shared_ptr<UltraCanvasUIElement> BuildOverviewTab() {
        const std::string base    = NormalizePath(GetResourcesDir() + "Docs/Modules/AudioFX/");
        const std::string svgName = "AudioFX.svg";

        std::string combined;
        std::string intro = LoadFile(base + "intro.md");
        if (intro.find_first_not_of(" \t\r\n") != std::string::npos) {
            combined += intro + "\n\n";
        }
        if (std::ifstream(UltraCanvas::PathFromUtf8(base + svgName)).good()) {
            combined += "![AudioFX architecture](" + svgName + ")\n\n";
        }

        combined += "## " + Tr("Playground effects") + "\n\n"
                    "| " + Tr("Category") + " | " + Tr("Effects") + " |\n|---|---|\n";
        for (const auto& cat : EffectCategories()) {
            combined += "| **" + cat.name + "** | ";
            for (size_t i = 0; i < cat.effects.size(); ++i) {
                if (i) combined += ", ";
                combined += cat.effects[i].name;
            }
            combined += " |\n";
        }
        combined += "\n" + Tr("Switch to the *Examples* tab to hear them on a sample or uploaded track.") + "\n";

        auto text = std::make_shared<UltraCanvasTextArea>("AudioFXOverview");
        text->size.width  = CSSLayout::Dimension::Pct(100);
        text->size.height = CSSLayout::Dimension::Pct(100);
        text->SetMarkdownBaseDirectory(base);
        text->SetText(combined);
        text->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
        text->SetReadOnly(true);
        text->SetWordWrap(true);
        text->SetCursorPosition(LineColumnIndex::INVALID);
        text->SetPadding(0, 5, 0, 7);
        return text;
    }

    // ---- Details tab: the full README documentation. ----
    std::shared_ptr<UltraCanvasUIElement> BuildDetailsTab() {
        const std::string base = NormalizePath(GetResourcesDir() + "Docs/Modules/AudioFX/");

        auto text = std::make_shared<UltraCanvasTextArea>("AudioFXDetails");
        text->size.width  = CSSLayout::Dimension::Pct(100);
        text->size.height = CSSLayout::Dimension::Pct(100);
        text->SetMarkdownBaseDirectory(base);
        text->SetText(LoadFile(base + "README.md"));
        text->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
        text->SetReadOnly(true);
        text->SetWordWrap(true);
        text->SetCursorPosition(LineColumnIndex::INVALID);
        text->SetPadding(0, 5, 0, 7);
        return text;
    }

    // ---- Examples tab: the interactive audio playground. ----
    std::shared_ptr<UltraCanvasUIElement> BuildExamplesTab() {
        const std::string audiosDir = NormalizePath(GetResourcesDir() + "media/audios/");
        const std::string iconsDir  = NormalizePath(GetResourcesDir() + "media/icons/");

        auto state = std::make_shared<PlaygroundState>();

        auto root = std::make_shared<UltraCanvasContainer>("AudioFXDemo", 0, 0, 1000, 700);
        // As tall as the tab, or a small window cuts the player off.
        root->size.height = CSSLayout::Dimension::Pct(100);
        root->layout.SetFlexColumn().SetFlexGap(8)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        root->SetPadding(10, 12, 10, 12);
        root->SetBackgroundColor(DemoKit::Themed(Colors::White));

        DemoKit::Add(root, DemoKit::CreateHeading("AudioFXDemoTitle", Tr("AudioFX playground")));

        // ===== Three columns: waveform + player | effect tree | options =====
        auto columns = std::make_shared<UltraCanvasContainer>("AudioFXColumns", 0, 0, 0, 0);
        columns->layout.SetFlexRow().SetFlexGap(12)
                       .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        columns->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        root->AddChild(columns);

        // ----- Left column: track selector + waveform + player -----
        auto leftCol = std::make_shared<UltraCanvasContainer>("AudioFXLeft", 0, 0, 0, 0);
        leftCol->layout.SetFlexColumn().SetFlexGap(8)
                       .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        leftCol->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        columns->AddChild(leftCol);

        // The sample dropdown and the upload button: a row that wraps, so a
        // narrow column puts the button under the dropdown instead of
        // spawning a scrollbar across the block (the kit row has none).
        auto sourceRow = DemoKit::CreateRow("AudioFXSourceRow", 8);
        sourceRow->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);
        DemoKit::Add(leftCol, sourceRow);

        DemoKit::AddText(sourceRow, "AudioFXSourceLabel", Tr("Sample track"));

        auto sampleDropdown = std::make_shared<UltraCanvasDropdown>("AudioFXSample", 0, 0, 260, 30);
        DemoKit::AddFixed(sourceRow, sampleDropdown);

        auto uploadBtn = std::make_shared<UltraCanvasButton>("AudioFXUpload", 0, 0, 130, 30, Tr("Upload audio"));
        DemoKit::AddFixed(sourceRow, uploadBtn);

        auto waveFrame = std::make_shared<UltraCanvasContainer>("AudioFXWaveFrame", 0, 0, 0, 0);
        waveFrame->layout.SetFlexColumn()
                         .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        waveFrame->SetBorders(1.0f, Color(200, 200, 205, 255), 4.0f);
        waveFrame->SetBackgroundColor(DemoKit::Themed(Color(246, 246, 248, 255)));
        waveFrame->SetPadding(6);
        waveFrame->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                             .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        leftCol->AddChild(waveFrame);

        auto waveform = CreateWaveformElement("AudioFXWave", 0, 0, 0, 0);
        waveform->SetOverlay(WaveformOverlay::RMSAndZeroAxis);
        waveform->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                            .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        waveFrame->AddChild(waveform);

        auto player = CreateAudioPlayer("AudioFXPlayer", 0, 0, 0, 56);
        player->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        leftCol->AddChild(player);

        auto status = DemoKit::CreateText("AudioFXStatus", "");
        status->SetFontSize(11);
        status->SetTextColor(DemoKit::Themed(Color(90, 90, 90, 255)));
        DemoKit::Add(leftCol, status);

        // ----- Middle column: the effect tree -----
        auto treeCol = std::make_shared<UltraCanvasContainer>("AudioFXTreeCol", 0, 0, 250, 0);
        treeCol->layout.SetFlexColumn().SetFlexGap(6)
                       .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        treeCol->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        columns->AddChild(treeCol);

        DemoKit::AddHeading(treeCol, "AudioFXTreeTitle", Tr("AudioFX effects"));

        auto tree = std::make_shared<UltraCanvasTreeView>("AudioFXTree", 0, 0, 250, 0);
        tree->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        TreeNodeData rootData("audiofx_root", Tr("AudioFX effects"));
        rootData.leftIcon = TreeNodeIcon(iconsDir + "audio.png", 16, 16);
        tree->SetRootNode(rootData);
        for (const auto& cat : EffectCategories()) {
            TreeNodeData catData("cat_" + cat.id, cat.name);
            catData.leftIcon = TreeNodeIcon(iconsDir + "folder.png", 16, 16);
            tree->AddNode("audiofx_root", catData);
            for (const auto& fx : cat.effects) {
                TreeNodeData fxData(fx.id, fx.name);
                fxData.leftIcon = TreeNodeIcon(iconsDir + "text.png", 16, 16);
                tree->AddNode("cat_" + cat.id, fxData);
            }
        }
        tree->ExpandAll();
        treeCol->AddChild(tree);

        // ----- Right column: options for the selected effect -----
        auto optionsCol = std::make_shared<UltraCanvasContainer>("AudioFXOptionsCol", 0, 0, 280, 0);
        optionsCol->layout.SetFlexColumn().SetFlexGap(6)
                          .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        optionsCol->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                              .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        columns->AddChild(optionsCol);

        DemoKit::AddHeading(optionsCol, "AudioFXOptionsTitle", Tr("Options"));

        // The graphic equalizer's ten sliders are taller than a small window.
        auto optionsBox = std::make_shared<UltraCanvasContainer>("AudioFXOptionsBox", 0, 0, 0, 0);
        ContainerStyle scrolling = optionsBox->GetContainerStyle();
        scrolling.autoShowScrollbars = true;
        scrolling.autoShowHorizontalScrollbar = false;
        optionsBox->SetContainerStyle(scrolling);
        optionsBox->layout.SetFlexColumn().SetFlexGap(8)
                          .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        optionsBox->SetBorders(1.0f, Color(200, 200, 205, 255), 4.0f);
        optionsBox->SetPadding(10);
        optionsBox->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                              .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        optionsCol->AddChild(optionsBox);

        // ===== Behaviour =====

        auto setStatus = [status](const std::string& text) {
            status->SetText(text);
            status->RequestRedraw();
        };

        // Hand a processed buffer to the player + waveform, preserving the
        // transport state so slider drags don't restart playback.
        auto showAudio = [state, player, waveform, setStatus](const AudioFXBuffer& audio) -> bool {
            if (!audio.IsValid()) {
                setStatus(Tr("Processing produced an empty buffer."));
                return false;
            }
            auto raw = player->GetPlayer();
            double pos = raw ? raw->GetPosition() : 0.0;
            bool wasPlaying = raw && raw->IsPlaying();

            player->LoadFromAudio(AudioFX_ToAudio(audio));
            AudioFXWaveformData envelope;
            AudioFX_GetWaveform(audio, envelope);
            waveform->SetFromAudioFX(envelope);
            waveform->SetPlayheadTime(0.0);

            if (pos > 0.0 && pos < audio.GetDuration()) player->Seek(pos);
            if (wasPlaying) player->Play();
            return true;
        };

        // Run the selected effect on the loaded source and present the result.
        auto runEffect = [state, showAudio, setStatus]() {
            AudioFXBuffer processed = state->original;
            if (AudioFXResult result = state->effect->apply(processed, state->params); !result) {
                setStatus(result.message);
                return;
            }
            if (!showAudio(processed)) return;
            std::string text = state->effect->name;
            if (!state->effect->params.empty()) {
                text += " (";
                for (size_t i = 0; i < state->effect->params.size(); ++i) {
                    if (i) text += ", ";
                    text += state->effect->params[i].label + " = " +
                            FormatParamValue(state->params[i]);
                }
                text += ")";
            }
            setStatus(text + " — " + state->effect->description + "\n" + DescribeLoudness(processed));
        };

        // Present the loaded source: with the selected effect, or as it is.
        auto applyCurrent = [state, showAudio, setStatus, runEffect]() {
            if (!state->original.IsValid()) return;
            if (!state->effect) {
                if (showAudio(state->original)) {
                    setStatus(Tr("Original track — pick an effect from the tree to process it.") + "\n" +
                              state->originalLoudness);
                }
                return;
            }
            // A slow effect takes seconds on a long track, in which nothing is
            // drawn: first the note that it is working, then the effect.
            auto* app = UltraCanvasApplication::GetInstance();
            if (!app) return runEffect();
            setStatus(TrF("Working: {0}…", state->effect->name));
            if (state->waiting != InvalidTimerId) app->StopTimer(state->waiting);
            state->waiting = app->StartTimer(40, false, [state, runEffect](TimerId) {
                state->waiting = InvalidTimerId;
                runEffect();
            });
        };

        // Decode a source track, truncated to a length that keeps slider drags
        // fluid, and run the current effect on it.
        auto loadSource = [state, player, applyCurrent, setStatus](const std::string& path) {
            auto audio = UCAudio::LoadFromFile(path);
            if (!audio || !audio->IsValid()) {
                state->original = AudioFXBuffer();
                setStatus(TrF("Could not load {0}", path) +
                          (UltraCanvasAudioDevices::IsAvailable()
                               ? std::string()
                               : "\n" + Tr("Audio backend not compiled in — rebuild with "
                                            "-DULTRACANVAS_ENABLE_AUDIO=ON.")));
                return;
            }
            AudioFXBuffer buffer;
            AudioFX_FromAudio(*audio, buffer);
            std::string note;
            if (buffer.GetDuration() > kMaxProcessingSeconds) {
                buffer.samples.resize(static_cast<size_t>(kMaxProcessingSeconds * buffer.sampleRate)
                                      * buffer.channels);
                note = " " + TrF("(truncated to {0} to keep the sliders interactive)",
                                 FormatDuration(kMaxProcessingSeconds));
            }
            state->original = std::move(buffer);
            state->originalLoudness = DescribeLoudness(state->original);
            state->audioPath = path;

            std::string name = PathToUtf8(PathFromUtf8(path).filename());
            player->SetTrackTitle(name);
            player->Stop();
            applyCurrent();
            if (!state->effect) {
                setStatus(TrF("{0} — {1}, {2} Hz, {3} ch{4}. Pick an effect from the tree.",
                              name, FormatDuration(state->original.GetDuration()),
                              state->original.sampleRate, state->original.channels, note) + "\n" +
                          state->originalLoudness);
            }
        };

        // Rebuild the options panel for the selected effect: one slider +
        // value label per parameter and a "Play original" reset button.
        auto rebuildOptions = std::make_shared<std::function<void()>>();
        *rebuildOptions = [state, optionsBox, applyCurrent, showAudio, setStatus]() {
            optionsBox->ClearChildren();

            if (!state->effect) {
                auto hint = DemoKit::AddText(optionsBox, "AudioFXOptHint",
                                             Tr("Select an effect in the tree to see its options."));
                hint->SetTextColor(Color(120, 120, 120, 255));
            } else {
                const Effect& fx = *state->effect;

                DemoKit::AddHeading(optionsBox, "AudioFXOptName", fx.name);

                auto desc = DemoKit::AddText(optionsBox, "AudioFXOptDesc", fx.description);
                desc->SetFontSize(11);
                desc->SetTextColor(DemoKit::Themed(Color(110, 110, 110, 255)));

                for (size_t i = 0; i < fx.params.size(); ++i) {
                    const EffectParam& param = fx.params[i];

                    auto valueLabel = DemoKit::AddText(optionsBox, "AudioFXOptLabel" + std::to_string(i),
                        TrF("{0}: {1}", param.label, FormatParamValue(state->params[i])));

                    auto slider = CreateHorizontalSlider(
                        "AudioFXOptSlider" + std::to_string(i), 0, 0, 0, 24,
                        param.minValue, param.maxValue);
                    slider->SetStep(param.step);
                    slider->SetValue(state->params[i]);
                    slider->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                                      .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
                    slider->onValueChanged = [state, applyCurrent, valueLabel, param, i](float value) {
                        if (i >= state->params.size()) return;
                        state->params[i] = value;
                        valueLabel->SetText(TrF("{0}: {1}", param.label, FormatParamValue(value)));
                        valueLabel->RequestRedraw();
                        applyCurrent();
                    };
                    optionsBox->AddChild(slider);
                }

                if (fx.params.empty()) {
                    auto none = DemoKit::AddText(optionsBox, "AudioFXOptNone",
                                                 Tr("This effect has no adjustable options."));
                    none->SetFontSize(11);
                    none->SetTextColor(Color(120, 120, 120, 255));
                }

                auto originalBtn = std::make_shared<UltraCanvasButton>(
                    "AudioFXPlayOriginal", 0, 0, 130, 28, Tr("Play original"));
                originalBtn->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
                originalBtn->onClick = [state, showAudio, setStatus]() {
                    if (!state->original.IsValid()) return;
                    if (showAudio(state->original)) {
                        setStatus(Tr("Original track (effect still selected — move a "
                                     "slider or re-select it to process again).") + "\n" +
                                  state->originalLoudness);
                    }
                };
                optionsBox->AddChild(originalBtn);
            }

            optionsBox->InvalidateLayout();
            optionsBox->RequestRedraw();
        };

        tree->onNodeSelected = [state, rebuildOptions, applyCurrent](TreeNode* node) {
            if (!node) return;
            const Effect* fx = FindEffect(node->data.nodeId);
            if (!fx) return;   // root / category nodes just expand
            state->effect = fx;
            state->params.clear();
            for (const auto& param : fx->params) state->params.push_back(param.defValue);
            (*rebuildOptions)();
            applyCurrent();
        };

        // ----- Playhead <-> transport sync (same wiring as the Waveform demo) -----
        std::weak_ptr<UltraCanvasWaveformElement> waveformWeak = waveform;
        if (auto rawPlayer = player->GetPlayer()) {
            auto prevPos = rawPlayer->onPositionChanged;
            rawPlayer->onPositionChanged = [prevPos, waveformWeak](double seconds) {
                if (prevPos) prevPos(seconds);
                if (auto w = waveformWeak.lock()) w->SetPlayheadTime(seconds);
            };
        }
        std::weak_ptr<UltraCanvasAudioPlayerElement> playerWeak = player;
        waveform->onSeek = [playerWeak](double seconds) {
            if (auto p = playerWeak.lock()) p->Seek(seconds);
        };

        // ----- Sample track dropdown (value = full path) -----
        const std::vector<std::string> samples = CollectSampleTracks(audiosDir);
        int defaultIndex = 0;
        for (size_t i = 0; i < samples.size(); ++i) {
            sampleDropdown->AddItem(DropdownItem(samples[i], audiosDir + samples[i]));
            if (samples[i] == "the_mountain-cinematic-489998.mp3")
                defaultIndex = static_cast<int>(i);
        }
        sampleDropdown->onSelectionChanged =
            [loadSource](int, const DropdownItem& item) { loadSource(item.value); };

        // ----- Upload a custom track through the native file dialog -----
        uploadBtn->onClick = [state, sampleDropdown, loadSource, setStatus]() {
            FileDialogOptions opts;
            opts.SetTitle(Tr("Open audio for AudioFX"));

            UltraCanvasFileLoader::OpenAudio(opts,
                [state, sampleDropdown, loadSource, setStatus](
                        const FileLoadResult& res, std::shared_ptr<UCAudio> audio) {
                    if (res.dialogResult != DialogResult::OK) {
                        setStatus(Tr("Upload cancelled."));
                        return;
                    }
                    if (!res.IsSuccess() || !audio || !audio->IsValid()) {
                        setStatus(TrF("Load failed: {0}", res.loadError));
                        return;
                    }
                    const std::string path = audio->GetSourcePath();
                    std::string name = PathToUtf8(PathFromUtf8(path).filename());
                    sampleDropdown->AddItem(DropdownItem(TrF("Custom: {0}", name), path));
                    sampleDropdown->SetSelectedIndex(sampleDropdown->GetItemCount() - 1, false);
                    loadSource(path);
                });
        };

        // Prime with the mountain-cinematic sample (or the first track found)
        // and an empty options panel.
        (*rebuildOptions)();
        if (!samples.empty()) {
            sampleDropdown->SetSelectedIndex(defaultIndex, false);
            loadSource(audiosDir + samples[defaultIndex]);
        } else {
            setStatus(TrF("No sample tracks found in {0}", audiosDir));
        }

        return root;
    }

} // anonymous namespace

// ===== AUDIOFX MODULE DEMO =====
    std::shared_ptr<UltraCanvasUIElement> UltraCanvasDemoApplication::CreateAudioFXExamples() {
        auto root = DemoKit::CreatePage("AudioFXExamples", Tr("Audio FX"),
                Tr("The AudioFX module: an overview, the full documentation and a live playground - "
                "pick a track, choose an effect, tune its options and hear the result."));
        // The documents and the playground scroll and size themselves: the
        // page is the area's height, not its content's.
        root->SetFillsArea(true);

        auto card = DemoKit::CreateCard("AudioFXCard");
        card->SetPadding(4);
        DemoKit::Add(root, card, 1);

        auto tabs = std::make_shared<UltraCanvasTabbedContainer>("AudioFXTabs", 0, 0, 0, 0);
        tabs->SetTabPosition(TabPosition::Top);
        DemoKit::StyleTabs(tabs);
        tabs->SetCloseMode(TabCloseMode::NoClose);
        tabs->SetTabHeight(30);

        tabs->AddTab(Tr("Overview"), BuildOverviewTab());
        tabs->AddTab(Tr("Details"),  BuildDetailsTab());
        tabs->AddTab(Tr("Examples"), BuildExamplesTab());
        tabs->SetActiveTab(0);

        DemoKit::Add(card, tabs, 1);
        // No taller than the area, whatever the tab holds: the tabs scroll
        // inside themselves.
        card->layoutItem.SetFlexShrink(1);
        tabs->layoutItem.SetFlexShrink(1);
        return root;
    }

} // namespace UltraCanvas

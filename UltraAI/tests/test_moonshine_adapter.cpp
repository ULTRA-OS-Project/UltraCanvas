// UltraAI/tests/test_moonshine_adapter.cpp
// The Moonshine text-to-speech adapter, against the real library. The
// checks that need no voice (the provider, the licence gate, the file list,
// the errors, the installer on a scripted transport) always run. The
// synthesis checks need the German voice's files in a folder named by
// ULTRAAI_TEST_MOONSHINE_ASSETS: the build fetches them
// (ULTRAAI_MOONSHINE_TEST_ASSETS=ON, about 47 MB) and `ctest` sets the
// variable; without it the test says SKIP for that part and passes.
//
// Uses plain asserts so the test suite has no third-party dependency.

#include "UltraAIMoonshine.h"
#include "UltraAI.h"
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

using namespace UltraAI;

namespace {

#define EXPECT_TRUE(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " #cond " at " << __FILE__ << ":" \
                  << __LINE__ << std::endl; std::abort(); } \
} while (0)

const char* kVoice = "piper_de_DE-thorsten-medium";
const char* kSentence = "Entschuldigung, wo ist der n\xC3\xA4" "chste Bahnhof?";

uint32_t Le32(const std::vector<uint8_t>& b, size_t at) {
    return b[at] | (b[at + 1] << 8) | (b[at + 2] << 16) | (static_cast<uint32_t>(b[at + 3]) << 24);
}

TextToSpeechConfig Config(const std::string& assets, const std::string& language = "de-de") {
    TextToSpeechConfig config;
    config.providerId = "moonshine";
    if (!assets.empty()) config.providerOptions["assetRoot"] = assets;
    config.providerOptions["language"] = language;
    return config;
}

SpeakRequest Request(TtsAudioFormat format = TtsAudioFormat::Wav) {
    SpeakRequest request;
    request.text = kSentence;
    request.format = format;
    return request;
}

} // namespace

int main() {
    // The provider is registered.
    bool registered = false;
    for (const auto& p : ListTextToSpeechProviders()) {
        if (p == "moonshine") registered = true;
    }
    EXPECT_TRUE(registered);

    // The licence list.
    EXPECT_TRUE(IsReviewedMoonshineVoice(kVoice));
    EXPECT_TRUE(IsReviewedMoonshineVoice("kokoro_af_heart"));
    EXPECT_TRUE(!IsReviewedMoonshineVoice("piper_de_DE-pavoque-low"));
    EXPECT_TRUE(!IsReviewedMoonshineVoice("piper_de_DE-thorsten-high"));
    EXPECT_TRUE(DefaultMoonshineVoice("de-de") == kVoice);
    EXPECT_TRUE(DefaultMoonshineVoice("de") == kVoice);
    EXPECT_TRUE(DefaultMoonshineVoice("en-us").empty());

    // What the German voice needs, as the library lists it.
    Error error;
    std::vector<MoonshineVoiceFile> files = MoonshineVoiceFiles("de-de", kVoice, "", &error);
    EXPECT_TRUE(error.IsOk());
    EXPECT_TRUE(files.size() == 6);
    bool dict = false, voiceJson = false;
    for (const auto& f : files) {
        EXPECT_TRUE(!f.present);
        EXPECT_TRUE(f.url.rfind("https://", 0) == 0);
        if (f.name == "de/dict.tsv") dict = true;
        if (f.name == "de/piper-voices/de_DE-thorsten-medium.onnx.json") voiceJson = true;
    }
    EXPECT_TRUE(dict && voiceJson);
    EXPECT_TRUE(MoonshineVoiceFiles("xx-xx", "", "", &error).empty());
    EXPECT_TRUE(error.code == ErrorCode::InvalidRequest);

    // Errors that need no voice.
    {
        auto tts = CreateTextToSpeech(Config(""), &error);
        EXPECT_TRUE(tts != nullptr);
        EXPECT_TRUE(tts->GetCapabilities().providerId == "moonshine");
        SpeakResponse r = tts->Speak(Request());
        EXPECT_TRUE(r.error.code == ErrorCode::InvalidRequest);          // no asset root
        EXPECT_TRUE(r.error.message.find("assetRoot") != std::string::npos);
        r = tts->Speak(Request(TtsAudioFormat::Mp3));
        EXPECT_TRUE(r.error.code == ErrorCode::UnsupportedFormat);
        SpeakRequest ssml = Request();
        ssml.ssml = true;
        EXPECT_TRUE(tts->Speak(ssml).error.code == ErrorCode::UnsupportedFormat);
        EXPECT_TRUE(!tts->CloneVoice({}).error.IsOk());
    }
    const std::filesystem::path empty = std::filesystem::temp_directory_path() / "ultraai-moonshine-test-empty";
    std::filesystem::remove_all(empty);
    std::filesystem::create_directories(empty);
    const std::string emptyRoot = UltraCanvas::PathToUtf8(empty);
    {
        auto tts = CreateTextToSpeech(Config(emptyRoot), &error);
        // Not installed: says how many files and where.
        SpeakResponse r = tts->Speak(Request());
        EXPECT_TRUE(r.error.code == ErrorCode::ModelNotFound);
        EXPECT_TRUE(r.error.message.find("6 file(s)") != std::string::npos);
        // The licence gate comes before the files.
        SpeakRequest nc = Request();
        nc.voiceId = "piper_de_DE-pavoque-low";
        r = tts->Speak(nc);
        EXPECT_TRUE(r.error.code == ErrorCode::InvalidRequest);
        EXPECT_TRUE(r.error.message.find("allowUnreviewedVoices") != std::string::npos);
        // Listed voices are the reviewed ones only, none installed.
        const std::vector<VoiceInfo> voices = tts->ListVoices("de-de");
        EXPECT_TRUE(voices.size() == 1 && voices[0].id == kVoice && voices[0].styles.empty());
        TextToSpeechConfig open = Config(emptyRoot);
        open.providerOptions["allowUnreviewedVoices"] = true;
        auto all = CreateTextToSpeech(open, &error);
        EXPECT_TRUE(all->ListVoices("de-de").size() > 1);
        nc.voiceId = "piper_de_DE-pavoque-low";
        EXPECT_TRUE(all->Speak(nc).error.code == ErrorCode::ModelNotFound);   // past the gate
    }

    // The installer, on a scripted transport: six GETs, files written whole.
    {
        ScriptedTransport transport;
        for (int i = 0; i < 6; ++i) {
            TransportResponse ok;
            ok.statusCode = 200;
            ok.body = "file-" + std::to_string(i);
            transport.ScriptResponse(ok);
        }
        size_t calls = 0;
        EXPECT_TRUE(InstallMoonshineVoice("de-de", kVoice, emptyRoot, transport, "https://mirror.example/tts/",
                                          [&](size_t, size_t total, const std::string&) { ++calls; return total == 6; },
                                          &error));
        EXPECT_TRUE(calls == 7);
        EXPECT_TRUE(transport.Requests().size() == 6);
        EXPECT_TRUE(transport.Requests()[0].method == "GET");
        EXPECT_TRUE(transport.Requests()[0].url == "https://mirror.example/tts/de/dict.tsv");
        std::ifstream in(empty / "de" / "dict.tsv", std::ios::binary);
        std::string body((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        EXPECT_TRUE(body == "file-0");
        for (const auto& f : MoonshineVoiceFiles("de-de", kVoice, emptyRoot, &error)) EXPECT_TRUE(f.present);
        // Nothing left to fetch; plain http is refused; a failed GET says so.
        ScriptedTransport idle;
        EXPECT_TRUE(InstallMoonshineVoice("de-de", kVoice, emptyRoot, idle, "", nullptr, &error));
        EXPECT_TRUE(idle.Requests().empty());
        std::filesystem::remove(empty / "de" / "dict.tsv");
        EXPECT_TRUE(!InstallMoonshineVoice("de-de", kVoice, emptyRoot, idle, "http://mirror.example/", nullptr, &error));
        EXPECT_TRUE(error.code == ErrorCode::InvalidRequest);
        ScriptedTransport failing;
        TransportResponse gone;
        gone.statusCode = 404;
        failing.ScriptResponse(gone);
        EXPECT_TRUE(!InstallMoonshineVoice("de-de", kVoice, emptyRoot, failing, "", nullptr, &error));
        EXPECT_TRUE(error.code == ErrorCode::NetworkError);
        EXPECT_TRUE(!std::filesystem::exists(empty / "de" / "dict.tsv"));
    }
    std::filesystem::remove_all(empty);

    const char* assets = std::getenv("ULTRAAI_TEST_MOONSHINE_ASSETS");
    if (!assets || !*assets) {
        std::cout << "test_moonshine_adapter: SKIP synthesis (ULTRAAI_TEST_MOONSHINE_ASSETS not set)" << std::endl;
        std::cout << "test_moonshine_adapter: all checks passed" << std::endl;
        return 0;
    }

    auto tts = CreateTextToSpeech(Config(assets), &error);
    const std::vector<VoiceInfo> voices = tts->ListVoices("");
    EXPECT_TRUE(voices.size() == 1 && voices[0].id == kVoice);
    EXPECT_TRUE(voices[0].styles.size() == 1 && voices[0].styles[0] == "installed");

    // A WAV: header, mono 16 bit, a plausible length, and not silence.
    SpeakResponse wav = tts->Speak(Request());
    EXPECT_TRUE(wav.error.IsOk());
    const std::vector<uint8_t>& b = wav.audio.bytes;
    EXPECT_TRUE(wav.audio.mimeType == "audio/wav");
    EXPECT_TRUE(b.size() > 44 && std::memcmp(b.data(), "RIFF", 4) == 0 && std::memcmp(b.data() + 8, "WAVEfmt ", 8) == 0);
    const uint32_t rate = Le32(b, 24);
    EXPECT_TRUE(rate >= 16000 && rate <= 48000);
    EXPECT_TRUE(Le32(b, 4) == b.size() - 8 && Le32(b, 40) == b.size() - 44);
    EXPECT_TRUE(wav.durationSec > 1.0 && wav.durationSec < 8.0);
    EXPECT_TRUE(std::fabs(wav.durationSec - (b.size() - 44) / 2.0 / rate) < 0.01);
    double sum = 0;
    for (size_t i = 44; i + 1 < b.size(); i += 2) {
        const int16_t s = static_cast<int16_t>(b[i] | (b[i + 1] << 8));
        sum += static_cast<double>(s) * s;
    }
    const double rms = std::sqrt(sum / ((b.size() - 44) / 2));
    EXPECT_TRUE(rms > 300.0);
    std::cout << "spoke " << wav.durationSec << " s at " << rate << " Hz, rms " << rms << std::endl;

    // Raw PCM: no header, two or four bytes a sample. A Piper voice varies
    // its timing from one run to the next, so lengths are compared loosely.
    const auto closeTo = [](double a, double b) { return a > b * 0.75 && a < b * 1.25; };
    SpeakResponse s16 = tts->Speak(Request(TtsAudioFormat::PcmS16Le));
    EXPECT_TRUE(s16.error.IsOk() && s16.audio.bytes.size() % 2 == 0);
    EXPECT_TRUE(s16.audio.bytes.size() == static_cast<size_t>(std::llround(s16.durationSec * rate)) * 2);
    EXPECT_TRUE(closeTo(s16.durationSec, wav.durationSec));
    SpeakResponse f32 = tts->Speak(Request(TtsAudioFormat::PcmF32Le));
    EXPECT_TRUE(f32.error.IsOk());
    EXPECT_TRUE(f32.audio.bytes.size() == static_cast<size_t>(std::llround(f32.durationSec * rate)) * 4);
    EXPECT_TRUE(closeTo(f32.durationSec, wav.durationSec));

    // Faster speech is shorter; volume 0 is silence.
    SpeakRequest fast = Request();
    fast.speed = 1.5;
    SpeakResponse quick = tts->Speak(fast);
    EXPECT_TRUE(quick.error.IsOk() && quick.durationSec < wav.durationSec * 0.9);
    SpeakRequest mute = Request(TtsAudioFormat::PcmS16Le);
    mute.volume = 0.0;
    SpeakResponse silent = tts->Speak(mute);
    EXPECT_TRUE(silent.error.IsOk());
    for (uint8_t v : silent.audio.bytes) EXPECT_TRUE(v == 0);

    // The request's language and voice win over the adapter's.
    auto english = CreateTextToSpeech(Config(assets, "en-us"), &error);
    SpeakRequest german = Request();
    german.language = "de-de";
    EXPECT_TRUE(english->Speak(german).error.IsOk());

    // Async and streaming deliver the same audio.
    SpeakResponse later = tts->SpeakAsync(Request()).get();
    EXPECT_TRUE(later.error.IsOk() && closeTo(later.durationSec, wav.durationSec));
    size_t chunkBytes = 0;
    bool done = false, failed = false;
    StreamHandle handle = tts->SpeakStream(Request(), [&](const TtsStreamEvent& e) {
        if (e.kind == TtsStreamEventKind::AudioChunk) chunkBytes += e.audioChunk.size();
        if (e.kind == TtsStreamEventKind::Done) done = true;
        if (e.kind == TtsStreamEventKind::Error) failed = true;
    });
    tts.reset();   // joins the stream's thread
    EXPECT_TRUE(handle->IsDone() && done && !failed && closeTo(static_cast<double>(chunkBytes), static_cast<double>(b.size())));

    std::cout << "test_moonshine_adapter: all checks passed" << std::endl;
    return 0;
}

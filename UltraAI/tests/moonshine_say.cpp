// UltraAI/tests/moonshine_say.cpp
// Speaks the text on standard input into a WAV file through the Moonshine
// adapter. A tool, not a test: scripts/tts_roundtrip.py runs it to measure
// how well a voice is understood, and it is the quickest way to hear one.
//
//   ultraai_moonshine_say --assets <folder> --out <file.wav>
//                         [--language de-de] [--voice <id>] [--speed 1.0]
//                         [--allow-unreviewed]
// Version: 0.1.0
// Last Modified: 2026-12-05
// Author: UltraAI Module

#include "UltraAIMoonshine.h"
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

#include <locale>
#include <sstream>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

using namespace UltraAI;

int main(int argc, char** argv) {
    TextToSpeechConfig config;
    config.providerOptions["language"] = std::string("de-de");
    SpeakRequest request;
    request.format = TtsAudioFormat::Wav;
    std::string out;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        const bool hasValue = i + 1 < argc;
        if (a == "--assets" && hasValue) config.providerOptions["assetRoot"] = std::string(argv[++i]);
        else if (a == "--language" && hasValue) config.providerOptions["language"] = std::string(argv[++i]);
        else if (a == "--voice" && hasValue) config.providerOptions["voice"] = std::string(argv[++i]);
        else if (a == "--speed" && hasValue) {
            // The classic locale: "1.5" whatever the desktop's decimal separator is.
            std::istringstream value(argv[++i]);
            value.imbue(std::locale::classic());
            value >> request.speed;
        }
        else if (a == "--out" && hasValue) out = argv[++i];
        else if (a == "--allow-unreviewed") config.providerOptions["allowUnreviewedVoices"] = true;
        else {
            std::cerr << "usage: ultraai_moonshine_say --assets <folder> --out <file.wav> "
                         "[--language de-de] [--voice <id>] [--speed 1.0] [--allow-unreviewed]\n"
                         "The text is read from standard input (UTF-8).\n";
            return 2;
        }
    }
    if (out.empty()) {
        std::cerr << "ultraai_moonshine_say: --out <file.wav> is missing\n";
        return 2;
    }
    request.text.assign(std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>());
    while (!request.text.empty() && (request.text.back() == '\n' || request.text.back() == '\r')) request.text.pop_back();

    Error error;
    auto tts = CreateMoonshineTextToSpeech(config, &error);
    const SpeakResponse spoken = tts->Speak(request);
    if (!spoken.error.IsOk()) {
        std::cerr << "ultraai_moonshine_say: " << spoken.error.message << "\n";
        return 1;
    }
    std::ofstream file(UltraCanvas::PathFromUtf8(out), std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(spoken.audio.bytes.data()),
               static_cast<std::streamsize>(spoken.audio.bytes.size()));
    if (!file) {
        std::cerr << "ultraai_moonshine_say: could not write " << out << "\n";
        return 1;
    }
    return 0;
}

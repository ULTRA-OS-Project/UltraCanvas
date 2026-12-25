// UltraAI/tests/marian_translate.cpp
// Translates standard input with the offline translator, one message a line:
//
//   ultraai_marian_translate <model folder> <source> <target> [--details]
//
// --details puts the message, the time it took and how sure the model was
// beside each translation, and the totals on standard error.
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module

#include "UltraAIMarianTranslator.h"

#include <chrono>
#include <cstdio>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    using namespace UltraAI;
    using Clock = std::chrono::steady_clock;
    const auto milliseconds = [](Clock::time_point since) {
        return std::chrono::duration<double, std::milli>(Clock::now() - since).count();
    };
    const bool details = argc == 5 && std::string(argv[4]) == "--details";
    if (argc != 4 && !details) {
        std::cerr << "usage: " << argv[0] << " <model folder> <source> <target> [--details]\n";
        return 2;
    }

    TranslatorConfig config;
    config.providerOptions["modelRoot"] = std::string(argv[1]);
    Error error;
    const std::unique_ptr<ITranslator> translator = CreateMarianTranslator(config, &error);
    if (!translator) {
        std::cerr << error.message << "\n";
        return 1;
    }

    TranslateRequest request;
    request.sourceLanguage = argv[2];
    request.targetLanguage = argv[3];
    const Clock::time_point beforeLoading = Clock::now();
    if (const TranslateResponse loaded = translator->Translate(request); !loaded.error.IsOk()) {
        std::cerr << loaded.error.message << "\n";
        return 1;
    }
    const double loading = milliseconds(beforeLoading);

    double total = 0.0;
    int messages = 0;
    for (std::string line; std::getline(std::cin, line);) {
        request.texts = {line};
        const Clock::time_point start = Clock::now();
        const TranslateResponse response = translator->Translate(request);
        const double took = milliseconds(start);
        if (!response.error.IsOk()) {
            std::cerr << response.error.message << "\n";
            return 1;
        }
        total += took;
        ++messages;
        const TranslateResult& result = response.results.front();
        if (details) std::printf("%5.0f ms  %.2f  %s\n                -> ", took, result.confidence, line.c_str());
        std::printf("%s\n", result.text.c_str());
    }
    if (details && messages > 0) {
        std::fprintf(stderr, "models loaded in %.0f ms; %d messages, %.0f ms each\n",
                     loading, messages, total / messages);
    }
    return 0;
}

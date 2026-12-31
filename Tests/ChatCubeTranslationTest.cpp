// Tests/ChatCubeTranslationTest.cpp
// Messages translated on this device (Apps/ChatCube/ui/ChatCubeTranslation.cpp):
//   - nothing is fetched on its own: a message whose language is not here is
//     left alone until Fetch is called;
//   - then it waits, says so under its words, and is given up - with why, in
//     the status line and beside the language - when the download fails, and
//     without a word when it is cancelled;
//   - models that are broken give an error, not a translation;
//   - an edited message has no translation any more; Hide, HideAll;
//   - what of a message is translated: no file name, link, emoji or Markdown
//     mark; the language to translate into;
//   - going while a download runs or waits does not hang.
// Languages would come from an address where nobody listens, into a folder of
// the test's own. With ULTRAAI_TEST_MARIAN_MODELS naming a folder with real
// models a message is translated too. Opens no window.
// Version: 1.0.1 - English is always here, with nothing to download
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "ChatCubeTranslation.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

using namespace ChatCube;
using namespace UltraCanvas;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

static void SetEnvironment(const char* name, const std::string& value) {
#ifdef _WIN32
    _putenv_s(name, value.c_str());
#else
    setenv(name, value.c_str(), 1);
#endif
}

// Stands for the UI thread: what is handed to it runs in Until().
class Loop {
public:
    Translation::ToUI Post() {
        return [this](std::function<void()> work) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                work_.push_back(std::move(work));
            }
            wake_.notify_one();
        };
    }
    bool Until(const std::function<bool()>& done) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (!done()) {
            std::function<void()> work;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                if (!wake_.wait_until(lock, end, [this]() { return !work_.empty(); })) return false;
                work = std::move(work_.front());
                work_.pop_front();
            }
            work();
        }
        return true;
    }

private:
    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<std::function<void()>> work_;
};

static UltraIMMessage Message(const std::string& id, const std::string& text) {
    UltraIMMessage message;
    message.clientMessageId = id;
    message.text = text;
    return message;
}

static void Words() {
    TEST("words: a text's", Translation::WordsOf(Message("1", "Hola")) == "Hola");
    TEST("words: without the marks of Markdown",
         Translation::WordsOf(Message("1", "# Hola\n\n- **uno**\n- dos")).find("**") == std::string::npos);
    TEST("words: none in an emoji or a link", Translation::WordsOf(Message("1", "\U0001F44D")).empty() &&
                                                  Translation::WordsOf(Message("1", "https://example.com/hola")).empty());
    UltraIMMessage file = Message("1", "factura.pdf");
    file.type = UltraIMMessageType::File;
    TEST("words: not a file's name", Translation::WordsOf(file).empty());

    TEST("guess: Spanish", Translation::Guess(Message("1", "¿Vienes mañana a la fiesta?"), {}) == "es");
    TEST("guess: not clear", Translation::Guess(Message("1", "Hallo"), {}).empty());
    TEST("guess: the same person's other messages", Translation::Guess(Message("1", "Hallo"), {"Wo bist du gerade?"}) == "de");

    TEST("target: the one chosen", Translation::Target("ru") == "ru");
    TEST("target: the one ChatCube speaks, when none is chosen",
         Translation::Target("") == Translation::Target(UltraLocalisation::CurrentLanguage()));
    TEST("target: one of a region", Translation::Target("pt-BR") == "pt");
}

// Files that are there, but no models.
static void PutBrokenModels(const std::filesystem::path& folder, const std::string& language) {
    for (const std::string& direction : {language + "-en", "en-" + language}) {
        std::filesystem::create_directories(folder / PathFromUtf8(direction));
        for (const char* name : {"model.bin", "vocab.spm"})
            std::ofstream(folder / PathFromUtf8(direction) / name, std::ios::binary) << "not a model";
    }
}

static void States(const std::filesystem::path& folder) {
    Loop loop;
    Translation translation(loop.Post());
    std::string error;
    translation.onError = [&](const std::string& text) { error = text; };

    const UltraIMMessage hola = Message("hola", "¿Vienes mañana a la fiesta?");
    TEST("missing: Spanish", translation.Missing("es", "en") == std::vector<std::string>{"es"});
    TEST("missing: both, through English", translation.Missing("es", "de") == (std::vector<std::string>{"es", "de"}));
    // Settings lists English without a button: there is nothing to download or remove.
    TEST("missing: English is always here", translation.StateOf("en").stage == Translation::Stage::Here &&
                                                translation.StateOf("en").bytes == 0);
    TEST("missing: what it takes", translation.StateOf("es").bytes > 50000000);

    translation.Translate(hola, "es", "en");
    TEST("a language that is not here is not fetched by itself",
         !translation.Of(hola) && translation.StateOf("es").stage == Translation::Stage::Missing &&
             !std::filesystem::exists(folder));

    // Asked for, and nobody answers.
    translation.Fetch("es");
    translation.Fetch("es");
    translation.Translate(hola, "es", "en");
    TEST("it waits for the language", translation.IsWaiting(hola) && translation.Of(hola) &&
                                          !translation.Of(hola)->caption.empty() && translation.Of(hola)->text.empty());
    TEST("the download failed", loop.Until([&]() { return !error.empty(); }));
    TEST("then nothing waits any more", !translation.Of(hola) && !translation.IsWaiting(hola));
    TEST("and the language says why", translation.StateOf("es").stage == Translation::Stage::Missing &&
                                          !translation.StateOf("es").error.empty());

    // Cancelled: from the message, with what else waits for that language.
    error.clear();
    const UltraIMMessage other = Message("other", "Nos vemos el sábado");
    const UltraIMMessage third = Message("third", "Поезд отменили");
    translation.Fetch("es");
    translation.Fetch("ru");
    translation.Translate(hola, "es", "en");
    translation.Translate(other, "es", "en");
    translation.Translate(third, "ru", "en");
    translation.StopWaiting(hola);
    TEST("cancelled: both that waited for it", !translation.Of(hola) && !translation.Of(other));
    TEST("cancelled: not the one waiting for another", translation.IsWaiting(third));
    TEST("cancelled: without a word", error.empty() && translation.StateOf("es").error.empty());
    translation.StopFetching("ru");
    TEST("cancelled: the other too", !translation.Of(third));

    // Broken models.
    PutBrokenModels(folder, "es");
    TEST("here", translation.StateOf("es").stage == Translation::Stage::Here && translation.Missing("es", "en").empty());
    translation.Translate(hola, "es", "en");
    TEST("it is being translated", translation.Of(hola) && translation.Of(hola)->text.empty() && !translation.IsWaiting(hola));
    TEST("an edited message has no translation", !translation.Of(Message("hola", "¿Vienes?")));
    TEST("broken models are an error", loop.Until([&]() { return !error.empty(); }) && !translation.Of(hola));

    translation.Translate(hola, "es", "en");
    translation.Translate(other, "es", "en");
    translation.Hide("hola");
    TEST("hidden: the one", !translation.Of(hola) && translation.Of(other));
    translation.HideAll();
    TEST("hidden: all", !translation.Of(other));

    bool removed = false;
    translation.Remove("es", [&](bool gone) { removed = gone; });
    TEST("removed", loop.Until([&]() { return removed; }) && translation.StateOf("es").stage == Translation::Stage::Missing);

    // Gone with a download on its way and others waiting: ends at once.
    translation.Fetch("fr");
    translation.Fetch("pt");
    translation.Fetch("ru");
}

static void RealModels(const std::string& models) {
    SetEnvironment("ULTRAAI_MARIAN_MODELS", models);
    Loop loop;
    Translation translation(loop.Post());
    const UltraIMMessage message = Message("1", "¿Puedes traer las llaves mañana?");
    translation.Translate(message, "es", "de");
    TEST("real models: translated", loop.Until([&]() {
        const MessageTranslation* shown = translation.Of(message);
        return !shown || !shown->text.empty();
    }) && translation.Of(message) && translation.Of(message)->text.find("Schlüssel") != std::string::npos);
    translation.Rest();
    translation.Translate(message, "es", "en");
    TEST("real models: again after a rest", loop.Until([&]() {
        const MessageTranslation* shown = translation.Of(message);
        return !shown || !shown->text.empty();
    }) && translation.Of(message) && translation.Of(message)->text.find("keys") != std::string::npos);
}

int main() {
    if (!Translation::IsBuiltIn()) {
        std::cerr << "SKIP: this build cannot translate" << std::endl;
        return 0;
    }
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path folder = fs::temp_directory_path(ec) / "ultracanvas-chatcubetranslation-test";
    fs::remove_all(folder, ec);
    SetEnvironment("ULTRAAI_MARIAN_MODELS", PathToUtf8(folder));
    SetEnvironment("ULTRAAI_MARIAN_MODEL_URL", "http://127.0.0.1:9");
    Words();
    States(folder);
    fs::remove_all(folder, ec);
    const std::string models = GetEnvUtf8("ULTRAAI_TEST_MARIAN_MODELS");
    if (models.empty()) std::cerr << "SKIP: real models (ULTRAAI_TEST_MARIAN_MODELS is not set)" << std::endl;
    else RealModels(models);

    std::cerr << (testCount - failCount) << " of " << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}

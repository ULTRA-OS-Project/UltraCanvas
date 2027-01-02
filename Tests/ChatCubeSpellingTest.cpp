// Tests/ChatCubeSpellingTest.cpp
// The spelling of ChatCube's message field (Apps/ChatCube/ui/ChatCubeSpelling.cpp)
// with two small dictionaries of its own, English and German, whatever the
// computer has:
//   * misspelled words are marked; code, addresses, @names, #tags and smileys
//     are not;
//   * automatic: a German message of four words switches to German, and the
//     field at the status line says "Auto: Deutsch"; a shorter one does not,
//     and what was found of one message does not hold for the next;
//   * chosen by hand, a language stays, whatever is written, and the field
//     says "Deutsch" alone; "Detect Language Automatically" takes that back;
//   * the Auto-correct box corrects a word as it is typed - but not the first
//     words of a message in the other language -, turns checking on with it,
//     and shows off while nothing is checked;
//   * every change is kept (the choices, and the call that saves them).
//
// Needs a window: run it under Xvfb. Skips itself when there is no display.
// Author: UltraCanvas Framework

#include "ChatCubeSpelling.h"

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasWindow.h"

#include <chrono>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;
using ChatCube::ComposerSpelling;
using ChatCube::SpellingChoices;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
    using UltraCanvasApplicationBase::ProcessTimers;
};

// Two languages of a dozen words each.
class TwoLanguages : public ISpellCheckBackend {
public:
    std::string GetBackendName() const override { return "two-languages"; }
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::vector<SpellLanguageInfo> EnumerateLanguages() override {
        std::vector<SpellLanguageInfo> languages;
        for (const char* code : {"en", "de"}) {
            SpellLanguageInfo info = ResolveSpellLanguageNames(code);
            info.isAvailable = true;
            languages.push_back(info);
        }
        return languages;
    }
    bool SetLanguage(const std::string& code) override {
        if (code != "en" && code != "de") return false;
        current_ = code;
        return true;
    }
    std::string GetLanguage() const override { return current_; }
    bool IsWordCorrect(const std::string& word) override {
        static const std::set<std::string> english = {"hello", "we", "meet", "today", "the", "message", "is", "here",
                                                      "and", "then", "go", "home"};
        static const std::set<std::string> german = {"hallo", "wie", "geht", "es", "dir", "heute", "wir", "gehen",
                                                     "dann", "nach", "hause", "und"};
        return (current_ == "de" ? german : english).count(SpellCheckText::ToLowerAscii(word)) != 0;
    }
    std::vector<std::string> GetSuggestions(const std::string& word, int) override {
        if (current_ == "en" && word == "mesage") return {"message"};
        if (current_ == "en" && word == "hallo") return {"hello"};
        return {};
    }

private:
    std::string current_;
};

// The field, the two controls and the keyboard.
struct Composer {
    TestApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;
    std::shared_ptr<UltraCanvasTextArea> input;
    UltraCanvasCheckbox* correct = nullptr;
    UltraCanvasButton* language = nullptr;

    // Events, posted tasks and frames, until `done` or two seconds have passed.
    bool Until(const std::function<bool()>& done) const {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        do {
            app.ProcessTimers();
            app.ProcessPostedTasks();
            DisplayTest::Frame(window, {input});
            if (done()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        } while (std::chrono::steady_clock::now() < end);
        return done();
    }
    // Long enough for a check, a detection and what they post to be through.
    void Settle() const {
        auto& service = UltraCanvasSpellChecker::Instance();
        int quiet = 0;
        Until([&]() { return (quiet = service.HasPendingWork() ? 0 : quiet + 1) > 40; });
    }
    // `slowly`: as a person types - every letter's check is through before the
    // next one, so the text is looked at with half a word at its end, too.
    void Type(const std::string& text, bool slowly = false) const {
        for (char c : text) {
            UCEvent event;
            event.type = UCEventType::KeyDown;
            event.targetWindow = window;
            event.nativeWindowHandle = window->GetNativeHandle();
            event.virtualKey = c == ' ' ? UCKeys::Space : UCKeys::Unknown;
            event.text = std::string(1, c);
            app.DispatchEvent(event);
            event.type = UCEventType::KeyUp;
            event.text.clear();
            app.DispatchEvent(event);
            if (!slowly) continue;
            int quiet = 0;
            Until([&]() { return (quiet = UltraCanvasSpellChecker::Instance().HasPendingWork() ? 0 : quiet + 1) > 5; });
        }
    }
    std::vector<std::string> Marked() const {
        std::vector<std::string> words;
        for (const SpellError& error : input->GetSpellErrors()) words.push_back(error.word);
        return words;
    }
};

// Chooses an entry of the language menu; false when there is none.
bool Choose(ComposerSpelling& spelling, const std::string& label) {
    for (MenuItemData& item : spelling.LanguageMenuItems()) {
        if (item.label != label) continue;
        if (item.type == MenuItemType::Checkbox && item.onToggle) item.onToggle(!item.checked);
        else if (item.onClick) item.onClick();
        else return false;
        return true;
    }
    return false;
}

// The language entries that are marked as the one in use.
std::vector<std::string> Ticked(ComposerSpelling& spelling) {
    std::vector<std::string> labels;
    for (const MenuItemData& item : spelling.LanguageMenuItems())
        if (item.type == MenuItemType::Radio && item.checked) labels.push_back(item.label);
    return labels;
}

} // namespace

int main() {
    std::cerr << "ChatCubeSpellingTest" << std::endl;
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("ChatCubeSpellingTest")) SKIP_ALL("application would not initialise");
    WindowConfig config;
    config.title = "ChatCubeSpellingTest";
    config.width = 640;
    config.height = 200;
    auto window = CreateWindow(config);
    if (!window) SKIP_ALL("window creation failed");

    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    service.SetBackend(std::make_unique<TwoLanguages>());
    service.SetReplacementListPath("");      // not the list of whoever runs this
    service.SetUserDictionaryPath("");
    service.SetLanguage("en");

    SpellingChoices choices;
    int kept = 0;
    ComposerSpelling spelling(choices, [&kept]() { ++kept; });
    auto input = std::make_shared<UltraCanvasTextArea>("input", 10, 10, 600, 100);
    input->SetEditingMode(TextAreaEditingMode::PlainText);
    window->AddChild(input);
    auto controls = spelling.BuildControls(*window);
    window->AddChild(controls);
    window->Show();

    Composer composer{app, window, input};
    composer.correct = dynamic_cast<UltraCanvasCheckbox*>(controls->FindChildById("cc-auto-correct"));
    composer.language = dynamic_cast<UltraCanvasButton*>(controls->FindChildById("cc-spelling-language"));
    if (!composer.correct || !composer.language) {
        TEST("the status line has the box and the language", false);
        return 1;
    }
    TEST("nothing is shown before the checker started", !controls->IsVisible());
    spelling.Start(input);
    TEST("then both controls are", controls->IsVisible());
    TEST("automatic at first, and the field says which language", composer.language->GetText() == "Auto: English");
    TEST("nothing is corrected until it is asked for", !composer.correct->IsChecked() && !choices.autoCorrect);
    TEST("starting changes none of the choices", kept == 0);

    if (!DisplayTest::FocusElement(app, window, input)) SKIP_ALL("the window would not take the focus");

    // ----- marks -----
    composer.Type("hello the mesage is here ");
    composer.Until([&]() { return !composer.Marked().empty(); });
    TEST("a misspelled word is marked", composer.Marked() == std::vector<std::string>{"mesage"});
    composer.Settle();
    TEST("and left as it was typed", input->GetText() == "hello the mesage is here ");
    input->SetText("hello @serge:cube.org the `kubectl` message is here #standup :thumbsup: https://ultraos.eu/docs mesage");
    composer.Until([&]() { return !composer.Marked().empty(); });
    composer.Settle();
    TEST("code, names, tags, smileys and addresses are not", composer.Marked() == std::vector<std::string>{"mesage"});

    // ----- the language found by itself -----
    input->SetText("");
    composer.Type("hallo wie geht ");
    composer.Settle();
    TEST("three words are too few to tell the language", service.GetLanguage() == "en");
    composer.Type("es dir ");
    composer.Until([&]() { return service.GetLanguage() == "de"; });
    TEST("a German message is checked in German", service.GetLanguage() == "de");
    TEST("the field at the status line follows", composer.language->GetText() == "Auto: Deutsch");
    composer.Until([&]() { return composer.Marked().empty(); });
    composer.Settle();
    TEST("none of its words is marked any more", composer.Marked().empty());
    TEST("the next start begins with that language", choices.language == "de" && choices.autoLanguage && kept == 1);
    input->SetText("xaaa xbbb xccc xddd xeee xfff xggg xhhh xiii xjjj ");
    composer.Settle();
    TEST("a message in no language leaves it", service.GetLanguage() == "de");
    input->SetText("");
    composer.Type("we meet today then ", true);
    composer.Until([&]() { return service.GetLanguage() == "en"; });
    TEST("and the next, shorter one is looked at anew, typed letter by letter", service.GetLanguage() == "en");
    input->SetText("");
    composer.Type("hallo es geht dann ");
    composer.Until([&]() { return service.GetLanguage() == "de"; });
    TEST("the menu marks the automatic choice, not a language",
         Ticked(spelling) == std::vector<std::string>{"Detect Language Automatically"});

    // ----- chosen by hand -----
    TEST("a language can be chosen", Choose(spelling, "Deutsch"));
    TEST("the field names it alone", composer.language->GetText() == "Deutsch" && !choices.autoLanguage);
    TEST("the menu marks it", Ticked(spelling) == std::vector<std::string>{"Deutsch"});
    input->SetText("");
    composer.Type("hello we meet today and then go home ");
    composer.Settle();
    TEST("it stays, whatever is written", service.GetLanguage() == "de" && composer.Marked().size() == 8);
    TEST("automatic again", Choose(spelling, "Detect Language Automatically") && choices.autoLanguage);
    composer.Until([&]() { return service.GetLanguage() == "en"; });
    TEST("what is already written tells the language",
         service.GetLanguage() == "en" && composer.language->GetText() == "Auto: English");

    // ----- correcting -----
    composer.correct->SetChecked(true);      // as a click does
    TEST("the box switches it on", choices.autoCorrect && service.IsAutoCorrectEnabled());
    input->SetText("");
    composer.Type("hello the mesage ");
    composer.Until([&]() { return input->GetText() == "hello the message "; });
    TEST("a word is corrected once it is typed", input->GetText() == "hello the message ");
    input->SetText("");
    composer.Type("hallo ");
    composer.Settle();
    TEST("the first word of a German message is not made English", input->GetText() == "hallo ");
    input->SetText("");
    composer.Type("hello the `mesage ` ");
    composer.Type("is here ");
    composer.Settle();
    TEST("code is not", input->GetText() == "hello the `mesage ` is here ");

    // ----- off -----
    input->SetText("hello mesage");
    composer.Until([&]() { return !composer.Marked().empty(); });
    TEST("checking can be switched off", Choose(spelling, "Check spelling") && !choices.check);
    TEST("no word is marked then", composer.Marked().empty() && !input->IsSpellCheckEnabled());
    TEST("the field and the box say so",
         composer.language->GetText() == "Spelling: off" && !composer.correct->IsChecked());
    TEST("but the box's choice is kept", choices.autoCorrect);
    composer.correct->SetChecked(true);
    TEST("ticking the box checks again", choices.check && input->IsSpellCheckEnabled() && composer.correct->IsChecked());
    const int before = kept;
    composer.correct->SetChecked(false);
    TEST("and unticking it only stops the correcting",
         !choices.autoCorrect && choices.check && !service.IsAutoCorrectEnabled() && kept == before + 1);

    window->Close();
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount ? 1 : 0;
}

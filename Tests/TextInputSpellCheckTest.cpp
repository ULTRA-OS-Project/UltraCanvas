// Tests/TextInputSpellCheckTest.cpp
// Spell checking in a one-line field (UltraCanvasTextInput::SetSpellCheckEnabled):
// the marks, the menu by the mouse and by F7, the words corrected as they are
// typed and taken back, and the fields that are never checked.
//
// In a real window, with keys and clicks through the application, against a
// dictionary of its own. Runs headless under Xvfb and skips itself without a
// display.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasAccessibility.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"

#include <chrono>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;

static int checkCount = 0;
static int failCount = 0;

#define CHECK(name, condition)                                                \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        checkCount++;                                                         \
    } while (0)

namespace {

int Skip(const std::string& reason) {
    const bool required = DisplayTest::DisplayRequired();
    std::cerr << (required ? "FAIL: a display was required, and " : "SKIP: whole suite: ") << reason << std::endl;
    return required ? 1 : 0;
}

// A dictionary of a few words, with what it suggests for some that are none.
// It remembers what it was asked about.
class FewWordsBackend : public ISpellCheckBackend {
public:
    std::string GetBackendName() const override { return "few words"; }
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::vector<SpellLanguageInfo> EnumerateLanguages() override {
        SpellLanguageInfo info = ResolveSpellLanguageNames("en-US");
        info.code = "en-US";
        info.isAvailable = true;
        return { info };
    }
    bool SetLanguage(const std::string& languageCode) override { return languageCode == "en-US"; }
    std::string GetLanguage() const override { return "en-US"; }
    bool IsWordCorrect(const std::string& word) override {
        std::lock_guard<std::mutex> lock(mutex);
        asked += word + " ";
        static const std::set<std::string> words = {
            "a", "all", "and", "cat", "end", "he", "here", "I", "intelligent", "is", "it", "me", "mistake", "mistakes",
            "moor", "more", "occurred", "of", "Oh", "saw", "sentence", "so", "some", "Some", "tech", "the", "to", "well",
            "words", std::string(120, 'x'),
        };
        return words.count(word) != 0;
    }
    std::vector<std::string> GetSuggestions(const std::string& word, int) override {
        static const std::map<std::string, std::vector<std::string>> suggestions = {
            {"teh", {"the", "tech"}}, {"mistaek", {"mistakes", "mistake"}}, {"sentance", {"sentence"}},
            {"occured", {"occurred"}}, {"mor", {"moor", "more"}}, {"eintelligent", {"intelligent"}},
        };
        const auto found = suggestions.find(word);
        return found == suggestions.end() ? std::vector<std::string>() : found->second;
    }
    bool WasAsked(const std::string& word) {
        std::lock_guard<std::mutex> lock(mutex);
        return asked.find(word) != std::string::npos;
    }

private:
    std::mutex mutex;
    std::string asked;
};

// The event loop's part in handing the checker's answers to the field.
class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplication::ProcessPostedTasks;
};

struct Hands {
    TestApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;
    std::shared_ptr<UltraCanvasTextInput> field;

    void Press(UCKeys key, const std::string& text = std::string(), bool ctrl = false, bool shift = false) const {
        UCEvent event;
        event.type = UCEventType::KeyDown;
        event.targetWindow = window;
        event.nativeWindowHandle = window->GetNativeHandle();
        event.virtualKey = key;
        event.text = text;
        event.ctrl = ctrl;
        event.shift = shift;
        app.DispatchEvent(event);
        event.type = UCEventType::KeyUp;
        event.text.clear();
        app.DispatchEvent(event);
    }
    void Type(const std::string& text) const {
        for (char c : text) Press(c == ' ' ? UCKeys::Space : UCKeys::Unknown, std::string(1, c));
    }
    void RightClick(const Point2Di& at) const {
        const Point2Df origin = field->GetPositionInWindow();
        UCEvent event;
        event.targetWindow = window;
        event.nativeWindowHandle = window->GetNativeHandle();
        event.button = UCMouseButton::Right;
        event.pointer = event.pointerWindow =
            Point2Di(static_cast<int>(origin.x) + at.x, static_cast<int>(origin.y) + at.y);
        for (const UCEventType type : { UCEventType::MouseDown, UCEventType::MouseUp }) {
            event.type = type;
            app.DispatchEvent(event);
        }
    }
    // In the middle of the character at a byte offset.
    Point2Di At(size_t byte) const {
        const Rect2Df box = field->GetTextPositionBounds(byte);
        return Point2Di(static_cast<int>(box.x + box.width / 2), static_cast<int>(box.y + box.height / 2));
    }
    UltraCanvasMenu* Menu() const {
        PopupElement* popup = window->GetActivePopupElement();
        return popup ? dynamic_cast<UltraCanvasMenu*>(popup->element) : nullptr;
    }
    std::string MenuLabels() const {
        std::string labels;
        UltraCanvasMenu* menu = Menu();
        for (int i = 0; menu && menu->GetItem(i); ++i) {
            const MenuItemData& item = *menu->GetItem(i);
            labels += (labels.empty() ? "" : ",") + (item.type == MenuItemType::Separator ? std::string("|") : item.label);
        }
        return labels;
    }

    bool Settle(const std::function<bool()>& done, int frames = 200) const {
        for (int i = 0; i < frames; ++i) {
            app.ProcessPostedTasks();
            DisplayTest::Frame(window, { field });
            if (done()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return done();
    }
    bool Becomes(const std::string& expected) const {
        const bool reached = Settle([&]() { return field->GetText() == expected; });
        if (!reached) std::cerr << "      the text is: " << field->GetText() << std::endl;
        return reached;
    }
    // Long enough for a correction to have arrived.
    void Pause() const {
        Settle([]() { return !UltraCanvasSpellChecker::Instance().HasPendingWork(); });
        Settle([]() { return false; }, 12);
    }
    bool Stays(const std::string& expected) const {
        Pause();
        if (field->GetText() != expected) std::cerr << "      the text is: " << field->GetText() << std::endl;
        return field->GetText() == expected;
    }
    void Start(const std::string& text) const {
        field->SetText(text);
        field->SetCaretPosition(text.size());
        field->SetFocus(true);
    }
    std::string Marked() const {
        std::string words;
        for (const SpellError& error : field->GetSpellErrors()) words += (words.empty() ? "" : ",") + error.word;
        return words;
    }
    bool Marks(const std::string& words) const {
        const bool reached = Settle([&]() { return Marked() == words; });
        if (!reached) std::cerr << "      marked: " << Marked() << std::endl;
        return reached;
    }
};

} // namespace

int main() {
    if (!std::getenv("DISPLAY")) return Skip("no DISPLAY");
    TestApplication app;
    if (!app.Initialize("TextInputSpellCheckTest")) return Skip("the application would not initialise");

    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    auto ownBackend = std::make_unique<FewWordsBackend>();
    FewWordsBackend& backend = *ownBackend;
    service.SetBackend(std::move(ownBackend));
    service.SetReplacementListPath("");   // not the lists of whoever runs this
    service.SetUserDictionaryPath("");
    CHECK("The dictionary of the test is in use", service.SetLanguage("en-US"));
    service.SetMode(SpellCheckMode::AsYouType);

    WindowConfig config;
    config.title = "TextInputSpellCheckTest";
    config.width = 640;
    config.height = 400;
    auto window = CreateWindow(config);
    if (!window) return Skip("the window could not be created");
    window->Show();
    auto field = TextInputBuilder().SetIdentifier("Field").SetPosition(10, 10).SetSize(400, 30).Build();
    auto other = CreateTextInput("Other", 10, 60, 400, 30);
    window->AddChild(field);
    window->AddChild(other);
    const Hands screen{ app, window, field };
    if (!DisplayTest::FocusElement(app, window, field)) return Skip("the window could not be activated");

    // ===== THE MARKS =====
    CHECK("A field is not checked by itself", !field->IsSpellCheckEnabled());
    screen.Start("so teh mistaek");
    CHECK("And marks nothing then", screen.Stays("so teh mistaek") && field->GetSpellErrors().empty());
    const Rect2Di fieldRect(10, 10, 400, 30);
    const Color markColour = service.GetStyle().markColor;
    CHECK("Nor shows a mark", !DisplayTest::RowShows(window, fieldRect, markColour));

    field->SetSpellCheckEnabled(true);
    CHECK("Switched on, the misspelled words are marked", screen.Marks("teh,mistaek"));
    DisplayTest::Frame(window, { field });
    CHECK("With a line under them", DisplayTest::RowShows(window, fieldRect, markColour));
    CHECK("The offsets are the text's", field->GetSpellErrors().size() == 2 && field->GetSpellErrors()[1].startByte == 7);

    field->SetCaretPosition(0);
    screen.Type("Oh ");
    CHECK("Text typed in front moves the marks along at once",
          field->GetSpellErrors().size() == 2 && screen.Settle([]() { return true; }) && field->GetSpellErrors()[0].startByte == 6);
    if (IAccessibleText* spoken = field->GetAccessibleTextInterface()) {
        int from = 0, to = 0;
        const bool inWord = spoken->GetAttributesAt(7, from, to).misspelled;
        CHECK("A screen reader is told of the word", inWord && from == 6 && to == 9);
        const bool beside = spoken->GetAttributesAt(9, from, to).misspelled;
        CHECK("And of the text between two of them", !beside && from == 9 && to == 10);
    }
    service.IgnoreWord("teh");
    CHECK("An ignored word loses its mark without a key", screen.Marks("mistaek"));
    service.RequestRecheck();   // which drops the ignored words
    CHECK("And gets it back", screen.Marks("teh,mistaek"));

    // ===== WHAT IS NOT CHECKED =====
    field->SetText("hunter");
    CHECK("The text of a plain field is checked", screen.Marks("hunter"));
    field->SetInputType(TextInputType::Email);
    CHECK("An address is not", field->GetSpellErrors().empty() && screen.Stays("hunter") && field->GetSpellErrors().empty());
    field->SetInputType(TextInputType::Search);
    CHECK("What is searched for is", screen.Marks("hunter"));
    field->SetReadOnly(true);
    CHECK("Nothing in a field that cannot be changed", screen.Marks(""));
    field->SetReadOnly(false);
    field->SetInputType(TextInputType::Password);
    field->SetText("");
    screen.Start("");
    screen.Type("grue ");
    CHECK("A password is not marked", screen.Stays("grue ") && field->GetSpellErrors().empty());
    CHECK("The checker never sees it", !backend.WasAsked("grue"));
    field->SetInputType(TextInputType::Text);

    size_t skipFrom = std::string::npos;
    field->onPrepareSpellCheck = [&skipFrom](SpellCheckOptions& options, const std::string& text) {
        skipFrom = text.find("sentance");
        const size_t from = skipFrom;
        options.shouldSkipRange = [from](size_t start, size_t) { return start == from; };
    };
    field->SetText("teh sentance");
    CHECK("The program can leave words out", screen.Marks("teh") && skipFrom == 4);
    field->onPrepareSpellCheck = nullptr;
    field->RunSpellCheck();
    CHECK("And ask for another check", screen.Marks("teh,sentance"));

    // ===== THE MENU =====
    int changes = 0;
    field->onTextChanged = [&changes](const std::string&) { ++changes; };
    screen.Start("so teh cat");
    CHECK("A word to click on", screen.Marks("teh"));
    screen.RightClick(screen.At(4));
    CHECK("A right-click on it offers what was meant, and the edit commands",
          screen.MenuLabels() == "the,tech,|,Add to Dictionary,Ignore,Add to Replacement List...,|,Cut,Copy,Paste,Select All");
    if (screen.Menu() && screen.Menu()->GetItem(0)->onClick) screen.Menu()->GetItem(0)->onClick();
    if (screen.Menu()) screen.Menu()->CloseMenu();
    CHECK("Which replaces it", field->GetText() == "so the cat" && changes == 1);
    field->Undo();
    CHECK("In one undo step", field->GetText() == "so teh cat");
    screen.Marks("teh");
    screen.RightClick(screen.At(8));
    CHECK("Beside it the menu is the edit menu", screen.MenuLabels() == "Cut,Copy,Paste,Select All");
    if (screen.Menu()) screen.Menu()->CloseMenu();
    screen.Start("so teh");
    screen.Marks("teh");
    screen.RightClick(Point2Di(300, 15));
    CHECK("As it is behind the text", screen.MenuLabels() == "Cut,Copy,Paste,Select All");
    if (screen.Menu()) screen.Menu()->CloseMenu();
    field->SetEditContextMenu(false);
    screen.RightClick(Point2Di(300, 15));
    CHECK("A field without the edit menu", screen.Menu() == nullptr);
    screen.RightClick(screen.At(4));
    CHECK("Still offers what a word was meant to be", screen.MenuLabels().rfind("the,tech,|", 0) == 0);
    if (screen.Menu()) screen.Menu()->CloseMenu();
    field->SetEditContextMenu(true);

    // ===== BY KEY =====
    screen.Start("teh cat and mistaek here");
    screen.Marks("teh,mistaek");
    screen.Press(UCKeys::F7);
    CHECK("F7 opens the menu at the last misspelled word", screen.MenuLabels().rfind("mistake,mistakes,|", 0) == 0);
    screen.Press(UCKeys::Escape);
    screen.Press(UCKeys::F7);
    CHECK("Again, at the one before", screen.MenuLabels().rfind("the,tech,|", 0) == 0);
    screen.Press(UCKeys::Return);
    CHECK("Enter takes the first entry", field->GetText() == "the cat and mistaek here" && screen.Menu() == nullptr);
    CHECK("With the caret where it was in the text", field->GetCaretPosition() == 24 && field->IsFocused());
    screen.Start("Some mor eintelligent words");
    screen.Marks("mor,eintelligent");
    screen.Press(UCKeys::F7);
    screen.Press(UCKeys::Return);
    CHECK("Two words with the space in the wrong place are one correction", field->GetText() == "Some more intelligent words");
    screen.Start("teh " + std::string(120, 'x') + " end");
    screen.Marks("teh");
    CHECK("The word is scrolled out of the field", field->GetTextPositionBounds(0).x < 0);
    screen.Press(UCKeys::F7);
    CHECK("F7 brings it into view", screen.Menu() && field->GetTextPositionBounds(0).x >= 0 && field->GetCaretPosition() == 128);
    screen.Press(UCKeys::Escape);
    screen.Start("all is well");
    screen.Marks("");
    screen.Press(UCKeys::F7);
    CHECK("Without one there is no menu", screen.Menu() == nullptr);

    // ===== CORRECTED AS IT IS TYPED =====
    screen.Start("");
    screen.Type("teh cat ");
    CHECK("Nothing is corrected while the user has it switched off", screen.Stays("teh cat "));
    service.SetAutoCorrectEnabled(true);
    screen.Start("");
    screen.Type("I saw teh");
    CHECK("A word being typed is left alone", screen.Stays("I saw teh"));
    changes = 0;
    screen.Type(" ");
    CHECK("The space after it corrects it", screen.Becomes("I saw the "));
    CHECK("The program hears of the space and of the correction", changes == 2);
    CHECK("The caret stays behind the space", field->GetCaretPosition() == 10);
    screen.Start("");
    screen.Type("it occured to me,");
    CHECK("Typed on before the answer came, the word is found again", screen.Becomes("it occurred to me,"));
    CHECK("And the caret is still at the end", field->GetCaretPosition() == 18);
    screen.Start("");
    for (const std::string word : { "a ", "mor ", "eintelligent ", "t ", "he ", "ofthe " }) {
        screen.Type(word);
        screen.Pause();   // no one types faster than the answer comes
    }
    CHECK("The space in the wrong place as well", screen.Becomes("a more intelligent the of the "));

    screen.Start("");
    screen.Type("so teh ");
    screen.Becomes("so the ");
    screen.Press(UCKeys::Z, "", true);
    CHECK("Undo gives the word back as it was typed", field->GetText() == "so teh " && field->GetCaretPosition() == 7);
    screen.Type("teh ");
    CHECK("And it is not corrected a second time", screen.Stays("so teh teh "));
    service.ClearRejectedAutoCorrections();
    screen.Start("");
    screen.Type("so teh ");
    screen.Becomes("so the ");
    screen.Press(UCKeys::Z, "", true);
    screen.Press(UCKeys::Y, "", true);
    CHECK("Redo makes the correction again", field->GetText() == "so the " && !service.IsAutoCorrectionRejected("teh"));

    screen.Start("");
    field->SetMaxLength(8);
    screen.Type("occured ");
    CHECK("Not beyond the length the field allows", screen.Stays("occured "));
    field->SetMaxLength(-1);
    screen.Start("");
    screen.Type("teh ");
    other->SetFocus(true);
    CHECK("Nor once the field was left", screen.Stays("teh "));
    screen.Start("");
    field->SetAutoCorrectEnabled(false);
    screen.Type("teh ");
    CHECK("A field may be left out", screen.Stays("teh ") && screen.Marks("teh"));

    // ===== SWITCHED OFF, AND GONE =====
    field->SetSpellCheckEnabled(false);
    CHECK("Switched off, the marks are gone", field->GetSpellErrors().empty() && screen.Stays("teh "));
    auto shortLived = TextInputBuilder().SetIdentifier("Short").SetPosition(10, 110).SetSize(400, 30)
                          .SetText("teh mistaek").SpellCheck().AutoCorrect(false).Build();
    CHECK("The builder has both switches", shortLived->IsSpellCheckEnabled() && !shortLived->IsAutoCorrectEnabled());
    window->AddChild(shortLived);
    DisplayTest::Frame(window, { shortLived });
    window->RemoveChild(shortLived);
    shortLived.reset();
    CHECK("A field may go while its check is under way", screen.Stays("teh "));

    service.Shutdown();
    std::cerr << (checkCount - failCount) << "/" << checkCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}

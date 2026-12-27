// TextAreaSpellCheckTest.cpp
// Runtime test for UltraCanvasTextArea spell check and character-range geometry
// Version: 1.2.0 - the replacement list while typing
// Version: 1.1.0 - words corrected as they are typed, and their undo; the suggestions
//                  opened and chosen from the keyboard (F7, the context-menu key)
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
//
// Unlike SpellCheckerTest (which is framework-independent), this one needs a
// real window and render context: the whole point is that the mapping from a
// document byte offset to an on-screen rectangle goes through the live line
// layouts, scroll offsets and gutter width.
//
// Runs headless under Xvfb. Skips - rather than fails - when no display or no
// dictionary is available, so it stays usable on a bare CI machine.

#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"
#include "DisplayTestSupport.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasSpellChecker.h"

#include <chrono>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <thread>

using namespace UltraCanvas;

static int testCount = 0;
static int failCount = 0;
static int skipCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl;  \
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
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;      \
        return 0;                                                             \
    } while (0)

namespace {

// Drives frames until `done` holds, or the budget runs out. Results are drained
// during Render, so the frames have to actually happen - and the predicate is
// evaluated only after at least one frame, since the errors still on hand at
// entry describe the previous text.
// In a real application the element is repainted because the spell service
// posts a redraw through UltraCanvasApplication::PostToUIThread, which the
// event loop drains. This harness drives frames by hand (DisplayTestSupport.h)
// and never runs that loop, so it marks the element dirty itself - what is
// under test here is the spell pipeline, not the dirty-rect plumbing.
bool PumpUntil(const std::shared_ptr<UltraCanvasWindow>& window,
               const std::shared_ptr<UltraCanvasTextArea>& area,
               const std::function<bool()>& done,
               int maxFrames = 300) {
    for (int frame = 0; frame < maxFrames; ++frame) {
        DisplayTest::Frame(window, {area});
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        if (done()) return true;
    }
    return done();
}

bool PumpUntilSpellErrors(const std::shared_ptr<UltraCanvasWindow>& window,
                          const std::shared_ptr<UltraCanvasTextArea>& area,
                          int maxFrames = 300) {
    return PumpUntil(window, area, [&area]() { return !area->GetSpellErrors().empty(); },
                     maxFrames);
}

const SpellError* FindError(const std::vector<SpellError>& errors,
                            const std::string& word) {
    for (const SpellError& error : errors) {
        if (error.word == word) return &error;
    }
    return nullptr;
}

// The event loop's part in handing the worker's corrections to the element.
class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplication::ProcessPostedTasks;
};

// The keyboard, through the application: an open menu gets the keys first.
struct Keyboard {
    TestApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;

    void Press(UCKeys key, const std::string& text = std::string(), bool shift = false, bool ctrl = false) const {
        UCEvent event;
        event.type = UCEventType::KeyDown;
        event.targetWindow = window;
        event.nativeWindowHandle = window->GetNativeHandle();
        event.virtualKey = key;
        event.text = text;
        event.shift = shift;
        event.ctrl = ctrl;
        app.DispatchEvent(event);
        event.type = UCEventType::KeyUp;
        event.text.clear();
        app.DispatchEvent(event);
    }
    void Type(const std::string& text) const {
        for (char c : text) {
            if (c == '\n') Press(UCKeys::Enter);
            else Press(c == ' ' ? UCKeys::Space : UCKeys::Unknown, std::string(1, c));
        }
    }
};

UltraCanvasMenu* OpenMenuOf(const std::shared_ptr<UltraCanvasWindow>& window) {
    PopupElement* popup = window->GetActivePopupElement();
    return popup ? dynamic_cast<UltraCanvasMenu*>(popup->element) : nullptr;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   TextArea Spell Check Runtime Suite"   << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("TextAreaSpellCheckTest")) SKIP_ALL("application would not initialise");

    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    if (!service.Initialize()) SKIP_ALL("spell service would not initialise");
    std::cerr << "   backend: " << service.GetBackendName() << std::endl;

    bool haveDictionary = false;
    for (const SpellLanguageInfo& info : service.GetAvailableLanguages()) {
        if (info.isAvailable && info.code.rfind("en", 0) == 0 &&
            service.SetLanguage(info.code)) {
            std::cerr << "   language: " << info.code << std::endl;
            haveDictionary = true;
            break;
        }
    }
    if (!haveDictionary) SKIP_ALL("no English dictionary installed");
    service.SetMode(SpellCheckMode::AsYouType);
    service.SetReplacementListPath("");   // not the list of whoever runs this

    WindowConfig cfg;
    cfg.title = "TextAreaSpellCheckTest";
    cfg.width = 800;
    cfg.height = 600;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");

    // UpdateAndRender() is a no-op on an unmapped window, and every check here
    // depends on frames actually being drawn.
    window->Show();

    auto area = std::make_shared<UltraCanvasTextArea>("SpellArea", 0, 0, 780, 560);
    window->AddChild(area);

    // ===== ENABLE / DISABLE =====
    std::cerr << "\n--- Enable and disable ---" << std::endl;
    TEST("Spell check starts disabled", !area->IsSpellCheckEnabled());
    area->SetSpellCheckEnabled(true);
    TEST("SetSpellCheckEnabled(true) sticks", area->IsSpellCheckEnabled());

    // ===== ERRORS APPEAR =====
    std::cerr << "\n--- Errors reach the element ---" << std::endl;
    const std::string text = "This sentance has a typo.\nSo does thiss line.";
    area->SetText(text);

    const bool gotErrors = PumpUntilSpellErrors(window, area);
    TEST("A queued check reaches the element while rendering", gotErrors);

    const std::vector<SpellError>& errors = area->GetSpellErrors();
    const SpellError* first = FindError(errors, "sentance");
    const SpellError* second = FindError(errors, "thiss");
    TEST("Misspelling on line 1 is reported", first != nullptr);
    TEST("Misspelling on line 2 is reported", second != nullptr);
    TEST("Byte offsets index the document text",
         first && text.substr(first->startByte, first->byteLength) == "sentance");
    TEST("Second line offsets index the document text",
         second && text.substr(second->startByte, second->byteLength) == "thiss");
    TEST("Correctly spelled words are not reported", FindError(errors, "This") == nullptr);

    // ===== CHARACTER RANGE GEOMETRY =====
    std::cerr << "\n--- GetCharacterRangeBounds ---" << std::endl;
    if (first && second) {
        const std::vector<Rect2Df> firstBounds =
            area->GetCharacterRangeBounds(first->startByte, first->byteLength);
        TEST("A visible word maps to at least one rectangle", !firstBounds.empty());

        if (!firstBounds.empty()) {
            const Rect2Df& box = firstBounds.front();
            TEST("Rectangle has positive width", box.width > 0.0f);
            TEST("Rectangle has positive height", box.height > 0.0f);
            TEST("Rectangle sits inside the element horizontally",
                 box.x >= 0.0f && box.x + box.width <= 800.0f);
            TEST("Rectangle sits inside the element vertically",
                 box.y >= 0.0f && box.y + box.height <= 600.0f);
        }

        // Word two is on the following line, so it must be lower on screen.
        const std::vector<Rect2Df> secondBounds =
            area->GetCharacterRangeBounds(second->startByte, second->byteLength);
        TEST("Word on the second line also maps", !secondBounds.empty());
        if (!firstBounds.empty() && !secondBounds.empty()) {
            TEST("A later line maps lower on screen",
                 secondBounds.front().y > firstBounds.front().y);
        }

        // A longer range must be wider than a shorter one starting at the same place.
        const std::vector<Rect2Df> shortRange =
            area->GetCharacterRangeBounds(first->startByte, 2);
        const std::vector<Rect2Df> longRange =
            area->GetCharacterRangeBounds(first->startByte, first->byteLength);
        TEST("A longer range yields a wider rectangle",
             !shortRange.empty() && !longRange.empty() &&
             longRange.front().width > shortRange.front().width);

        TEST("An empty range yields nothing",
             area->GetCharacterRangeBounds(first->startByte, 0).empty());
        TEST("An out-of-range offset yields nothing",
             area->GetCharacterRangeBounds(text.size() + 5000, 4).empty());
    }

    // ===== SUGGESTIONS =====
    std::cerr << "\n--- Suggestions ---" << std::endl;
    if (first) {
        const std::vector<std::string> suggestions =
            service.GetSuggestions(first->word, 8);
        TEST("The flagged word has suggestions", !suggestions.empty());
    }

    // ===== APPLYING A CORRECTION =====
    std::cerr << "\n--- ApplySpellSuggestion ---" << std::endl;
    if (first) {
        const SpellError target = *first;   // errors are rebuilt by the edit
        const bool applied = area->ApplySpellSuggestion(target, "sentence");
        TEST("Applying a suggestion succeeds", applied);
        TEST("The document text is corrected",
             area->GetText().find("This sentence has a typo.") != std::string::npos);
        TEST("The old spelling is gone",
             area->GetText().find("sentance") == std::string::npos);

        // The remaining misspelling must survive, with offsets valid against
        // the NEW text - proving results are not stale after an edit.
        area->RunSpellCheck();
        const bool recheck = PumpUntil(window, area, [&area]() {
            return FindError(area->GetSpellErrors(), "thiss") != nullptr;
        });
        TEST("A re-check after the edit produces results", recheck);
        const std::string updated = area->GetText();
        const SpellError* still = FindError(area->GetSpellErrors(), "thiss");
        TEST("The untouched misspelling is still reported", still != nullptr);
        TEST("Its offsets are valid against the corrected text",
             still && still->startByte + still->byteLength <= updated.size() &&
             updated.substr(still->startByte, still->byteLength) == "thiss");
        TEST("The corrected word is no longer flagged",
             FindError(area->GetSpellErrors(), "sentance") == nullptr);
    }

    // ===== TYPING ABOVE A MARK =====
    // Regression: every mark after the caret was dropped at each keystroke,
    // since its bytes had shifted, and came back only with the next result -
    // the squiggles below the line being typed blinked with every letter.
    std::cerr << "\n--- Typing above keeps the marks below ---" << std::endl;
    if (FindError(area->GetSpellErrors(), "thiss")) {
        area->SetCursorPosition({0, 0});
        area->InsertText("Truly ");
        // Checked before any frame is drawn, so no result for the edit can
        // have been taken: what is there was carried across the edit.
        const std::string edited = area->GetText();
        const SpellError* moved = FindError(area->GetSpellErrors(), "thiss");
        TEST("A mark below the edit survives it", moved != nullptr);
        TEST("It indexes the edited text",
             moved && moved->startByte + moved->byteLength <= edited.size() &&
             edited.substr(moved->startByte, moved->byteLength) == "thiss");
    }

    // ===== ADD TO DICTIONARY =====
    std::cerr << "\n--- User dictionary suppresses a flag ---" << std::endl;
    {
        area->SetText("Zorblax is a name.");
        const bool flagged = PumpUntil(window, area, [&area]() {
            return FindError(area->GetSpellErrors(), "Zorblax") != nullptr;
        });
        TEST("An unknown proper noun is flagged", flagged);

        service.IgnoreWord("Zorblax");
        area->RunSpellCheck();
        const bool cleared = PumpUntil(window, area, [&area]() {
            return FindError(area->GetSpellErrors(), "Zorblax") == nullptr;
        });
        TEST("Ignoring the word clears the flag", cleared);
        service.ClearIgnoredWords();
    }

    // ===== DISABLING CLEARS STATE =====
    std::cerr << "\n--- Disabling ---" << std::endl;
    {
        area->SetText("Another sentance with a typo.");
        PumpUntilSpellErrors(window, area);
        area->SetSpellCheckEnabled(false);
        TEST("Disabling clears the reported errors", area->GetSpellErrors().empty());
        DisplayTest::Frame(window, {area});
        TEST("Rendering while disabled reports nothing", area->GetSpellErrors().empty());
    }

    // ===== READ-ONLY GUARD =====
    std::cerr << "\n--- ReplaceTextRange guards ---" << std::endl;
    {
        area->SetText("hello world");
        area->SetReadOnly(true);
        TEST("A read-only area refuses a range replacement",
             !area->ReplaceTextRange(0, 5, "howdy"));
        area->SetReadOnly(false);
        TEST("A writable area accepts one", area->ReplaceTextRange(0, 5, "howdy"));
        TEST("The replacement landed", area->GetText() == "howdy world");

        // A zero-length range is an insertion at that offset, not at the caret.
        area->SetText("hello world");
        area->SetCursorPosition({0, 0});
        TEST("A zero-length range inserts", area->ReplaceTextRange(5, 0, " there"));
        TEST("The insertion landed at the offset, not the caret",
             area->GetText() == "hello there world");

        // Deleting with no replacement.
        area->SetText("hello there world");
        TEST("An empty replacement deletes", area->ReplaceTextRange(5, 6, ""));
        TEST("The deletion landed", area->GetText() == "hello world");

        // A range spanning the newline joins both lines.
        area->SetText("first\nsecond");
        TEST("A range across a line break is replaceable",
             area->ReplaceTextRange(5, 1, " "));
        TEST("The lines were joined", area->GetText() == "first second");
    }

    // ===== CORRECTING WHAT IS TYPED =====
    // Keys go in through the application and the corrections come back through
    // its queue, as they do in a program.
    std::cerr << "\n--- Words corrected as they are typed ---" << std::endl;
    const Keyboard keys{ app, window };
    const bool focused = DisplayTest::FocusElement(app, window, area);
    TEST("The area has the keyboard", focused);

    // Runs the queue until `done`, or for as long as a correction could take.
    const auto settle = [&app, &window, &area](const std::function<bool()>& done, int frames) {
        for (int i = 0; i < frames && !done(); ++i) {
            app.ProcessPostedTasks();
            DisplayTest::Frame(window, {area});
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return done();
    };
    const auto becomes = [&area, &settle](const std::string& expected) {
        const bool reached = settle([&area, &expected]() { return area->GetText() == expected; }, 300);
        if (!reached) std::cerr << "      the text is: " << area->GetText() << std::endl;
        return reached;
    };
    // Long enough for a correction to have arrived, had there been one.
    const auto stays = [&area, &settle, &service](const std::string& expected) {
        settle([&service]() { return !service.HasPendingWork(); }, 300);
        settle([]() { return false; }, 15);
        if (area->GetText() != expected) std::cerr << "      the text is: " << area->GetText() << std::endl;
        return area->GetText() == expected;
    };
    const auto start = [&area](const std::string& text) {
        area->SetText(text);
        area->SetCursorPosition({0, 0});
        area->SetFocus(true);
    };

    if (focused) {
        area->SetSpellCheckEnabled(true);
        start("");
        keys.Type("teh cat ");
        TEST("Nothing is corrected until it is switched on", stays("teh cat "));

        service.SetAutoCorrectEnabled(true);
        start("");
        const size_t stepsBefore = area->GetUndoSteps().size();
        keys.Type("I saw teh");
        TEST("A word being typed is left alone", stays("I saw teh"));
        keys.Type(" ");
        TEST("The space after it corrects it", becomes("I saw the "));
        TEST("The caret stays behind the space",
             area->GetCursorPosition().lineIndex == 0 && area->GetCursorPosition().columnIndex == 10);

        keys.Type("cat");
        TEST("Typing goes on where it was", area->GetText() == "I saw the cat");
        // "I ", "saw ", "teh ", the correction, "cat"
        TEST("The correction is an undo step of its own", area->GetUndoSteps().size() == stepsBefore + 5);

        // A longer correction moves the caret with the text it stands behind.
        start("");
        keys.Type("it occured to me,");
        TEST("Typed on before the answer came, the word is found again", becomes("it occurred to me,"));
        TEST("And the caret is still at the end", area->GetCursorPosition().columnIndex == 18);

        start("");
        keys.Type("dont\nknow teh\n");
        TEST("Enter completes a word too", becomes("don't\nknow the\n"));
        TEST("The caret is on the new line",
             area->GetCursorPosition().lineIndex == 2 && area->GetCursorPosition().columnIndex == 0);

        // Taken back, the word is left alone from then on.
        start("");
        keys.Type("so teh ");
        TEST("A correction to take back", becomes("so the "));
        keys.Press(UCKeys::Z, "", false, true);
        TEST("Undo gives the word back as it was typed", area->GetText() == "so teh ");
        TEST("With the caret where it was", area->GetCursorPosition().columnIndex == 7);
        keys.Type("and teh ");
        TEST("It is not corrected a second time", stays("so teh and teh "));
        service.ClearRejectedAutoCorrections();

        // The space in the wrong place: two words, and one.
        start("");
        keys.Type("a mor eintelligent ");
        TEST("A letter behind the space goes back in front of it", becomes("a more intelligent "));
        TEST("With the caret behind the word", area->GetCursorPosition().columnIndex == 19);
        keys.Type("way to do t he job, one ofthe ");
        TEST("One word in two, and two in one", becomes("a more intelligent way to do the job, one of the "));
        start("");
        keys.Type("a mor eintelligent ");
        becomes("a more intelligent ");
        keys.Press(UCKeys::Z, "", false, true);
        const std::string takenBack = area->GetText();
        TEST("One undo gives the letter back", takenBack.find("eintelligent ") != std::string::npos);
        keys.Type("a mor eintelligent ");
        TEST("And both are left alone from then on", stays(takenBack + "a mor eintelligent ") ||
                                                       stays(takenBack + "a more eintelligent "));
        service.ClearRejectedAutoCorrections();

        // Undone and redone, the correction holds.
        start("");
        keys.Type("so teh ");
        becomes("so the ");
        keys.Press(UCKeys::Z, "", false, true);
        keys.Press(UCKeys::Y, "", false, true);
        TEST("Redo makes the correction again", area->GetText() == "so the ");
        TEST("And the word counts as one to correct again", !service.IsAutoCorrectionRejected("teh"));

        // Only what is typed is corrected.
        start("");
        area->InsertText("teh cat ");
        TEST("Text inserted by the program is not corrected", stays("teh cat "));

        // The user went back into the word before the answer came.
        start("");
        keys.Type("teh ");
        area->SetCursorPosition({0, 2});
        TEST("A word the caret is in is left to the user", stays("teh "));

        start("");
        area->SetAutoCorrectEnabled(false);
        keys.Type("teh ");
        TEST("An area may be left out", stays("teh "));
        area->SetAutoCorrectEnabled(true);

        // What the host keeps from being checked is not corrected either.
        start("");
        area->onPrepareSpellCheck = [](SpellCheckOptions& options, const std::string& checked) {
            const size_t code = checked.find("code: ");
            options.shouldSkipRange = [code](size_t startByte, size_t) { return startByte > code; };
        };
        keys.Type("teh code: teh ");
        TEST("Code is left as it is typed", becomes("the code: teh ") && stays("the code: teh "));
        area->onPrepareSpellCheck = nullptr;

        // The view stays when the word that is corrected is far above.
        std::string page;
        for (int i = 0; i < 120; ++i) page += "a line of text\n";
        start(page + "sentance here");
        area->SetCursorPosition({120, 13});
        area->EnsureCursorVisible();
        const bool flagged = PumpUntil(window, area, [&area]() {
            return FindError(area->GetSpellErrors(), "sentance") != nullptr;
        });
        const SpellError* below = FindError(area->GetSpellErrors(), "sentance");
        TEST("The word at the end of a long text is flagged", flagged && below);
        if (below) {
            const SpellError error = *below;
            area->SetCursorPosition({0, 0});
            area->EnsureCursorVisible();
            DisplayTest::Frame(window, {area});
            const std::vector<Rect2Df> top = area->GetCharacterRangeBounds(0, 6);
            area->ApplySpellSuggestion(error, "sentence");
            DisplayTest::Frame(window, {area});
            const std::vector<Rect2Df> after = area->GetCharacterRangeBounds(0, 6);
            TEST("Correcting a word out of view does not move the view",
                 !top.empty() && !after.empty() && top.front().y == after.front().y);
            TEST("Nor the caret", area->GetCursorPosition().lineIndex == 0);
        }

        // The user's own replacements.
        const std::string greeting = "Mit freundlichen Gr\xC3\xBC\xC3\x9F" "en";
        service.SetReplacement("mfg", greeting);
        service.SetReplacement("(c)", "\xC2\xA9");
        start("");
        keys.Type("Danke, mfg ");
        TEST("A word of the replacement list is replaced", becomes("Danke, " + greeting + " "));
        TEST("The caret goes with it", area->GetCursorPosition().columnIndex == 31);
        keys.Type("Ada");
        TEST("And typing goes on behind it", area->GetText() == "Danke, " + greeting + " Ada");
        TEST("Its words are not corrected", stays("Danke, " + greeting + " Ada"));
        start("");
        keys.Type("Mfg,");
        TEST("With a capital, and ended by a comma", becomes(greeting + ","));
        start("");
        keys.Type("(c) ");
        TEST("A sign too, once", becomes("\xC2\xA9 ") && stays("\xC2\xA9 "));
        start("");
        keys.Type("mfg ");
        becomes(greeting + " ");
        keys.Press(UCKeys::Z, "", false, true);
        TEST("Undo gives back what was typed", area->GetText() == "mfg ");
        keys.Type("und mfg ");
        TEST("And it is left alone from then on", stays("mfg und mfg "));
        service.ClearRejectedAutoCorrections();
        service.SetReplacementListPath("");

        service.SetAutoCorrectEnabled(false);
    }

    // ===== THE SUGGESTIONS FROM THE KEYBOARD =====
    std::cerr << "\n--- Choosing a suggestion by keyboard ---" << std::endl;
    if (focused) {
        const std::string sample = "Here a sentance and thiss word.\nA later mistaek.";
        const auto ready = [&start, &window, &area, &sample]() {
            start(sample);
            return PumpUntil(window, area, [&area]() { return area->GetSpellErrors().size() == 3; });
        };

        TEST("Three words are flagged", ready());
        area->SetCursorPosition({0, 27});   // behind "thiss "
        keys.Press(UCKeys::F7);
        UltraCanvasMenu* menu = OpenMenuOf(window);
        TEST("F7 opens a menu", menu != nullptr);
        const std::vector<std::string> expected = service.GetSuggestions("thiss", 8);
        TEST("With the suggestions for the word before the caret",
             menu && !expected.empty() && menu->GetItem(0) && menu->GetItem(0)->label == expected.front());
        TEST("The caret stays where it is", area->GetCursorPosition().columnIndex == 27);
        DisplayTest::Frame(window, {area});

        keys.Press(UCKeys::Return);
        TEST("Enter takes the first one",
             !expected.empty() && area->GetText() == "Here a sentance and " + expected.front() + " word.\nA later mistaek.");
        TEST("And closes the menu", OpenMenuOf(window) == nullptr);
        TEST("The area still has the keyboard", area->IsFocused());

        ready();
        area->SetCursorPosition({0, 27});
        keys.Press(UCKeys::F7);
        keys.Press(UCKeys::Down);
        keys.Press(UCKeys::Return);
        TEST("The arrow keys choose another",
             expected.size() > 1 && area->GetText() == "Here a sentance and " + expected[1] + " word.\nA later mistaek.");
        keys.Press(UCKeys::Z, "", false, true);
        TEST("One undo takes it back", area->GetText() == sample);

        ready();
        area->SetCursorPosition({0, 27});
        keys.Press(UCKeys::F7);
        keys.Press(UCKeys::Escape);
        TEST("Escape closes the menu and changes nothing",
             OpenMenuOf(window) == nullptr && area->GetText() == sample);
        keys.Press(UCKeys::F7);
        menu = OpenMenuOf(window);
        const std::vector<std::string> forSentance = service.GetSuggestions("sentance", 8);
        TEST("F7 again goes on to the word before it",
             menu && !forSentance.empty() && menu->GetItem(0)->label == forSentance.front());
        keys.Press(UCKeys::Escape);
        keys.Press(UCKeys::F7);
        menu = OpenMenuOf(window);
        const std::vector<std::string> forMistaek = service.GetSuggestions("mistaek", 8);
        TEST("And past the first one to the last",
             menu && !forMistaek.empty() && menu->GetItem(0)->label == forMistaek.front());
        keys.Press(UCKeys::Return);
        const std::string lastLine = area->GetText().substr(area->GetText().find('\n') + 1);
        TEST("Which it corrects", !forMistaek.empty() && lastLine == "A later " + forMistaek.front() + ".");
        TEST("With the caret still in the first line",
             area->GetCursorPosition().lineIndex == 0 && area->GetCursorPosition().columnIndex == 27);

        // Two words, where the space between them is in the wrong place.
        start("Some mor eintelligent words");
        PumpUntil(window, area, [&area]() { return area->GetSpellErrors().size() == 2; });
        area->SetCursorPosition({0, 22});
        keys.Press(UCKeys::F7);
        menu = OpenMenuOf(window);
        TEST("F7 offers both words put right", menu && menu->GetItem(0) && menu->GetItem(0)->label == "more intelligent");
        keys.Press(UCKeys::Return);
        TEST("And Enter takes them", area->GetText() == "Some more intelligent words");
        keys.Press(UCKeys::Z, "", false, true);
        TEST("As one step", area->GetText() == "Some mor eintelligent words");

        // The context-menu key, at the caret.
        ready();
        area->SetCursorPosition({0, 15});   // right behind "sentance"
        keys.Press(UCKeys::Menu);
        menu = OpenMenuOf(window);
        TEST("The context-menu key opens the suggestions at the caret",
             menu && !forSentance.empty() && menu->GetItem(0)->label == forSentance.front());
        keys.Press(UCKeys::Escape);
        area->SetCursorPosition({0, 2});
        keys.Press(UCKeys::F10, "", true);
        menu = OpenMenuOf(window);
        TEST("Shift+F10 at another word opens the edit menu",
             menu && menu->GetItem(0) && menu->GetItem(0)->label != forSentance.front());
        keys.Press(UCKeys::Escape);

        // The host's own menu, as a right-click would open it.
        int asked = 0;
        std::string wordClicked;
        area->onContextMenu = [&asked, &wordClicked, &area](const UCEvent& event) {
            ++asked;
            const SpellError* error = area->GetSpellErrorAtPosition(event.pointer.x, event.pointer.y);
            wordClicked = error ? error->word : std::string();
            return true;
        };
        area->SetCursorPosition({0, 27});
        keys.Press(UCKeys::F7);
        TEST("The host is asked first, with a click on the word", asked == 1 && wordClicked == "thiss");
        area->onContextMenu = nullptr;

        // A word out of view is scrolled to.
        std::string page = "first mistaek here\n";
        for (int i = 0; i < 120; ++i) page += "a line of text\n";
        start(page);
        PumpUntil(window, area, [&area]() { return area->GetSpellErrors().size() == 1; });
        area->SetCursorPosition({120, 0});
        area->EnsureCursorVisible();
        DisplayTest::Frame(window, {area});
        TEST("The word is out of view", area->GetCharacterRangeBounds(6, 7).empty());
        keys.Press(UCKeys::F7);
        const std::vector<Rect2Df> seen = area->GetCharacterRangeBounds(6, 7);
        TEST("F7 scrolls to it",
             OpenMenuOf(window) != nullptr && !seen.empty() && seen.front().y >= 0.0f);
        keys.Press(UCKeys::Escape);

        // On the last line in view the menu has no room below: it opens above
        // the word, not over it - an application's own menu as well.
        start(page.substr(page.find('\n') + 1) + "sentance here");
        PumpUntil(window, area, [&area]() { return area->GetSpellErrors().size() == 1; });
        area->SetCursorPosition({120, 13});
        area->EnsureCursorVisible();
        DisplayTest::Frame(window, {area});
        std::shared_ptr<UltraCanvasMenu> hostMenu;
        for (const bool host : { false, true }) {
            if (host) {
                area->onContextMenu = [&hostMenu, &window](const UCEvent& event) {
                    hostMenu = std::make_shared<UltraCanvasMenu>("HostMenu", 0, 0, 150, 0);
                    hostMenu->SetMenuType(MenuType::PopupMenu);
                    for (int i = 0; i < 5; ++i) hostMenu->AddItem(MenuItemData::Action("Entry", []() {}));
                    hostMenu->OpenMenu(event.pointerWindow, *window, PopupElementSettings());
                    return true;
                };
            }
            keys.Press(UCKeys::F7);
            DisplayTest::Frame(window, {area});
            UltraCanvasMenu* low = OpenMenuOf(window);
            const std::vector<Rect2Df> word = area->GetCharacterRangeBounds(120 * 15, 8);
            TEST((host ? "A host's menu on the last line does not cover the word" : "The menu on the last line does not cover the word"),
                 low && !word.empty() && low->GetBoundsInWindow().height > 0 &&
                 low->GetBoundsInWindow().y + low->GetBoundsInWindow().height <= area->GetPositionInWindow().y + word.front().y + 1.0f);
            keys.Press(UCKeys::Escape);
        }
        area->onContextMenu = nullptr;

        // Nothing marked: the key is not the area's.
        start("All is well.");
        PumpUntil(window, area, [&area]() { return area->GetSpellErrors().empty(); });
        TEST("With nothing misspelled F7 opens nothing", !area->OpenSpellSuggestions() && OpenMenuOf(window) == nullptr);

        SpellSuggestionShortcut own;
        own.key = UCKeys::Period;
        own.ctrl = true;
        service.SetSuggestionShortcut(own);
        ready();
        keys.Press(UCKeys::F7);
        TEST("With another shortcut F7 does nothing", OpenMenuOf(window) == nullptr);
        keys.Press(UCKeys::Period, "", false, true);
        TEST("And that one opens the menu", OpenMenuOf(window) != nullptr);
        keys.Press(UCKeys::Escape);
        service.SetSuggestionShortcut(SpellSuggestionShortcut());
    }

    service.Shutdown();

    std::cerr << "\n========================================" << std::endl;
    std::cerr << "  " << (testCount - failCount) << "/" << testCount << " passed";
    if (skipCount > 0) std::cerr << ", " << skipCount << " skipped";
    std::cerr << std::endl;
    std::cerr << "========================================" << std::endl;

    return failCount == 0 ? 0 : 1;
}

// Tests/UltraMail/ComposeWindowTest.cpp
// The compose window (UltraMailComposeWindow) in a real window:
//   * closing it with something written asks "Save this email into the Draft
//     folder?": Yes hands the message to onSaveDraft and closes, No closes,
//     Escape goes back to writing, and a draft that could not be kept leaves
//     the window open;
//   * a window nothing was written in, or whose message was sent, closes
//     without the question; so does one only switched to Formatted;
//   * misspelled words are marked in the plain and in the formatted editor,
//     but not in the text a reply quotes;
//   * the Spelling menu turns checking off and on for every compose window;
//   * with Correct Spelling as You Type a misspelled word is corrected, and the
//     replacement list applied, in both editors, but not in quoted text;
//   * the subject line is checked and corrected as well, but for the subject
//     that is being answered;
//   * a cloud link that ends says until when it works, in both editors, and
//     one without an end says nothing of it.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.3.0 - cloud links
// Version: 1.2.0 - the subject line
// Version: 1.1.0 - Correct Spelling as You Type, Replacement List
// Version: 1.0.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"
#include "UltraMailComposeWindow.h"
#include "UltraMailSignature.h"   // PlainBodyToRichDocument
#include "UltraMailSpellCheck.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "../DisplayTestSupport.h"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace UltraCanvas;
using namespace UltraMail;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

// Without a display there is nothing to test, so the suite skips - unless
// ULTRACANVAS_TEST_DISPLAY_REQUIRED=1, which CI's virtual-display step sets.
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

// Drives the UI thread's work without entering the native event wait.
class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
    using UltraCanvasApplicationBase::ProcessTimers;
};

// Knows one misspelling, whatever dictionaries the computer has.
class OneWordBackend : public ISpellCheckBackend {
public:
    std::string GetBackendName() const override { return "one-word"; }
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::vector<SpellLanguageInfo> EnumerateLanguages() override {
        SpellLanguageInfo info = ResolveSpellLanguageNames("en_US");
        info.code = "en_US";
        info.isAvailable = true;
        return { info };
    }
    bool SetLanguage(const std::string& code) override {
        if (code != "en_US") return false;
        current_ = code;
        return true;
    }
    std::string GetLanguage() const override { return current_; }
    bool IsWordCorrect(const std::string& word) override { return word != "sentance"; }
    std::vector<std::string> GetSuggestions(const std::string&, int) override { return { "sentence" }; }

private:
    std::string current_;
};

// One compose window, wired as UltraMailApp::OpenComposer does it.
struct OpenWindow {
    std::shared_ptr<UltraCanvasWindow> window;
    std::shared_ptr<ComposeView>       view;
    std::shared_ptr<UltraCanvasContainer> root;
    std::vector<Draft> kept;
    bool keepWorks = true;
    bool closed = false;

    template <typename Element>
    Element* Find(const std::string& id) { return dynamic_cast<Element*>(root->FindChildById(id)); }
};

std::vector<std::weak_ptr<OpenWindow>>& Shown();

std::shared_ptr<OpenWindow> Open(const Draft& draft) {
    auto c = std::make_shared<OpenWindow>();
    WindowConfig cfg;
    cfg.title = "ComposeWindowTest";
    cfg.width = ComposeView::kPreferredWidth;
    cfg.height = 600;
    c->window = CreateWindow(cfg);
    if (!c->window) return nullptr;
    c->view = std::make_shared<ComposeView>();
    c->view->SetDraft(draft);
    c->view->SetParentWindow(c->window.get());
    c->root = c->view->Build();
    c->window->AddChild(c->root);
    c->view->Resize(static_cast<float>(cfg.width), static_cast<float>(cfg.height));
    OpenWindow* raw = c.get();
    c->view->onSaveDraft = [raw](const Draft& d) {
        if (raw->keepWorks) raw->kept.push_back(d);
        return raw->keepWorks;
    };
    c->window->onWindowClosing = [raw]() { return raw->view->AllowClose(); };
    c->window->onWindowClosed = [raw]() { raw->closed = true; };
    c->window->Show();
    Shown().push_back(c);
    return c;
}

// The compose windows on screen: an editor takes the finished checks when it
// is drawn.
std::vector<std::weak_ptr<OpenWindow>>& Shown() {
    static std::vector<std::weak_ptr<OpenWindow>> shown;
    return shown;
}

// The queued events, timers, posted tasks and a frame of every window, until
// `done` says so or two seconds have passed.
bool PumpUntil(TestApplication& app, const std::function<bool()>& done) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (std::chrono::steady_clock::now() < until) {
        app.ProcessEvents();
        app.ProcessTimers();
        app.ProcessPostedTasks();
        for (const auto& weak : Shown()) {
            auto c = weak.lock();
            if (!c || c->closed) continue;
            c->root->RequestRedraw();
            c->window->UpdateAndRender();
        }
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return done();
}

bool QuestionOpen() { return UltraCanvasDialogManager::GetCurrentModalDialog() != nullptr; }

// Answers the open question with the button labelled `label`.
bool Answer(const std::string& label) {
    auto dialog = UltraCanvasDialogManager::GetCurrentModalDialog();
    auto* button = dialog ? dynamic_cast<UltraCanvasButton*>(
                                dialog->FindChildById("DialogBtn_Custom_" + label)) : nullptr;
    if (!button || !button->onClick) return false;
    button->onClick();
    return true;
}

std::vector<std::string> Words(const std::vector<SpellError>& errors) {
    std::vector<std::string> words;
    for (const SpellError& e : errors) words.push_back(e.word);
    return words;
}

// The keyboard, through the application, as the window system sends it.
struct Keyboard {
    TestApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;

    void Press(UCKeys key, const std::string& text = std::string(), bool ctrl = false) const {
        UCEvent event;
        event.type = UCEventType::KeyDown;
        event.targetWindow = window;
        event.nativeWindowHandle = window->GetNativeHandle();
        event.virtualKey = key;
        event.text = text;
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

// An entry of the Spelling menu, which is the same in every window.
MenuItemData SpellingEntry(const std::string& label) {
    static const auto spelling = std::make_shared<ComposeSpelling>();   // its entries act on it later
    for (MenuItemData& item : spelling->SpellingMenuItems())
        if (item.label == label) return item;
    return MenuItemData();
}

Draft Message(const std::string& body) {
    Draft d;
    d.fromName = "Erika Example";
    d.fromAddr = "erika@example.com";
    d.to = {"bob@example.com"};
    d.subject = "Lunch";
    d.body = body;
    return d;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   UltraMail Compose Window Suite"        << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("ComposeWindowTest")) SKIP_ALL("application would not initialise");

    UltraCanvasSpellChecker::Instance().SetBackend(std::make_unique<OneWordBackend>());
    UltraCanvasSpellChecker::Instance().SetReplacementListPath("");   // not the list of whoever runs this
    int settingsSaved = 0;
    ComposeSpelling::SetSettings(SpellSettings{ true, "en_US", false },
                                 [&settingsSaved](const SpellSettings&) { ++settingsSaved; });

    // ----- nothing written -----
    {
        auto c = Open(Message("Hello"));
        if (!c) SKIP_ALL("window could not be created");
        TEST("an opened message has no unsaved changes", !c->view->HasUnsavedChanges());
        c->window->Close();
        PumpUntil(app, [&]() { return c->closed; });
        TEST("a window nothing was written in closes without a question", c->closed && !QuestionOpen());
    }

    // ----- something written -----
    {
        auto c = Open(Message("Hello"));
        auto* subject = c->Find<UltraCanvasTextInput>("cSubj");
        auto* plain = c->Find<UltraCanvasTextArea>("cBody");
        TEST("the compose window has its subject and body", subject && plain);
        if (!subject || !plain) return 1;
        subject->SetText("Lunch today");
        TEST("a changed subject is an unsaved change", c->view->HasUnsavedChanges());
        subject->SetText("Lunch");
        TEST("changed back, it is none", !c->view->HasUnsavedChanges());
        plain->SetText("Hello Bob");

        c->window->Close();
        TEST("closing asks first", PumpUntil(app, QuestionOpen) && !c->closed);
        c->window->Close();
        PumpUntil(app, []() { return false; });
        TEST("closing again does not ask twice", UltraCanvasDialogManager::GetActiveDialogCount() == 1);

        // Escape
        UltraCanvasDialogManager::GetCurrentModalDialog()->CloseDialog(DialogResult::Cancel);
        PumpUntil(app, []() { return !QuestionOpen(); });
        TEST("Escape goes back to writing", !c->closed && c->kept.empty() && plain->GetText() == "Hello Bob");

        c->keepWorks = false;
        c->window->Close();
        PumpUntil(app, QuestionOpen);
        TEST("the question is asked again, with a Yes", Answer("Yes"));
        PumpUntil(app, []() { return !QuestionOpen(); });
        TEST("a draft that could not be kept leaves the window open", !c->closed);

        c->keepWorks = true;
        c->window->Close();
        PumpUntil(app, QuestionOpen);
        Answer("Yes");
        PumpUntil(app, [&]() { return c->closed; });
        TEST("Yes keeps the message as written and closes the window",
             c->closed && c->kept.size() == 1 && c->kept[0].body == "Hello Bob" &&
             c->kept[0].subject == "Lunch" && c->kept[0].to == std::vector<std::string>{"bob@example.com"});
    }
    {
        auto c = Open(Message("Hello"));
        c->Find<UltraCanvasTextArea>("cBody")->SetText("Never mind");
        c->window->Close();
        PumpUntil(app, QuestionOpen);
        TEST("the question has a No", Answer("No"));
        PumpUntil(app, [&]() { return c->closed; });
        TEST("No closes the window and keeps nothing", c->closed && c->kept.empty());
    }
    {
        auto c = Open(Message("Hello"));
        c->Find<UltraCanvasTextArea>("cBody")->SetText("Sent");
        c->view->CloseWithoutAsking();
        PumpUntil(app, [&]() { return c->closed; });
        TEST("a sent message's window closes without a question", c->closed && !QuestionOpen());
    }

    {
        // A draft opened again and only looked at in the other editor.
        auto c = Open(Message("Hello Bob,\n\nsee you at noon.\n\n> When?\n"));
        auto* mode = c->Find<UltraCanvasSegmentedControl>("cMode");
        auto* rich = c->Find<UltraCanvasRichTextEdit>("cRich");
        TEST("the compose window has its Plain text | Formatted switch", mode && rich);
        if (mode && rich) {
            mode->SetSelectedIndex(1);
            PumpUntil(app, [&]() { return rich->IsVisible(); });
            TEST("switching to Formatted is no unsaved change",
                 rich->IsVisible() && !c->view->HasUnsavedChanges());
            rich->SelectAll();
            rich->ToggleBold();
            TEST("formatting the text is one", c->view->HasUnsavedChanges());
        }
        c->view->CloseWithoutAsking();
        PumpUntil(app, [&]() { return c->closed; });
    }

    // ----- spelling -----
    {
        auto c = Open(Message("A sentance here.\n\n> A sentance there.\n"));
        auto* plain = c->Find<UltraCanvasTextArea>("cBody");
        PumpUntil(app, [&]() { return !plain->GetSpellErrors().empty(); });
        TEST("a misspelled word is marked, the quoted one is not",
             Words(plain->GetSpellErrors()) == std::vector<std::string>{"sentance"} &&
             plain->GetSpellErrors()[0].startByte == 2);
        auto* button = c->Find<UltraCanvasButton>("cSpelling");
        TEST("the button names the language",
             button && button->GetText().rfind("Spelling: ", 0) == 0 && button->GetText() != "Spelling: off");

        auto other = Open(Message("One more sentance."));
        auto* otherPlain = other->Find<UltraCanvasTextArea>("cBody");
        PumpUntil(app, [&]() { return !otherPlain->GetSpellErrors().empty(); });
        TEST("a second compose window is checked as well", otherPlain->GetSpellErrors().size() == 1);
        if (button) {
            button->onClick();
            PumpUntil(app, []() { return false; });
        }
        const auto toggle = [&](bool on) {
            auto spelling = std::make_shared<ComposeSpelling>();   // any window's menu
            for (MenuItemData& item : spelling->SpellingMenuItems())
                if (item.type == MenuItemType::Checkbox && item.label == "Check Spelling" && item.onToggle) {
                    item.onToggle(on);
                    return true;
                }
            return false;
        };
        TEST("the Spelling menu has Check Spelling", toggle(false));
        PumpUntil(app, [&]() { return plain->GetSpellErrors().empty() && otherPlain->GetSpellErrors().empty(); });
        TEST("switched off, no window marks anything",
             plain->GetSpellErrors().empty() && otherPlain->GetSpellErrors().empty() &&
             button && button->GetText() == "Spelling: off");
        TEST("the choice is remembered", settingsSaved == 1 && !ComposeSpelling::Settings().enabled);
        toggle(true);
        PumpUntil(app, [&]() { return !plain->GetSpellErrors().empty() && !otherPlain->GetSpellErrors().empty(); });
        TEST("switched on again, both do",
             plain->GetSpellErrors().size() == 1 && otherPlain->GetSpellErrors().size() == 1);
        other->view->CloseWithoutAsking();
        c->view->CloseWithoutAsking();
        PumpUntil(app, [&]() { return c->closed && other->closed; });
    }
    {
        Draft d = Message("");
        auto document = PlainBodyToRichDocument("A sentance here.\nA sentance there.");
        if (document && document->blocks.size() == 2) document->blocks[1].quoteLevel = 1;
        d.richBody = document;
        auto c = Open(d);
        auto* rich = c->Find<UltraCanvasRichTextEdit>("cRich");
        TEST("a formatted message opens in the formatted editor", rich != nullptr);
        if (rich) {
            PumpUntil(app, [&]() { return !rich->GetSpellErrors().empty(); });
            TEST("the formatted editor marks what was written, not what is quoted",
                 rich->GetSpellErrors().size() == 1 && rich->GetSpellErrors()[0].startByte == 2);
        }
        TEST("a formatted message just opened has no unsaved changes", !c->view->HasUnsavedChanges());
        c->view->CloseWithoutAsking();
        PumpUntil(app, [&]() { return c->closed; });
    }

    // ----- words corrected as they are typed -----
    {
        UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
        const std::string greeting = "Mit freundlichen Gr\xC3\xBC\xC3\x9F" "en";
        service.SetReplacement("mfg", greeting);

        auto c = Open(Message(""));
        auto* plain = c->Find<UltraCanvasTextArea>("cBody");
        const Keyboard keys{app, c->window};
        const auto becomes = [&](const std::string& expected) {
            const bool reached = PumpUntil(app, [&]() { return plain->GetText() == expected; });
            if (!reached) std::cerr << "      the text is: " << plain->GetText() << std::endl;
            return reached;
        };
        // Long enough for a correction to have arrived, had there been one.
        const auto settle = [&]() {
            PumpUntil(app, [&]() { return !service.HasPendingWork(); });
            for (int i = 0; i < 10; ++i) {
                app.ProcessPostedTasks();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        };
        const auto stays = [&](const std::string& expected) { settle(); return becomes(expected); };

        plain->SetFocus(true);
        PumpUntil(app, [&]() { return plain->IsFocused(); });
        const int savedBefore = settingsSaved;
        const MenuItemData off = SpellingEntry("Correct Spelling as You Type");
        TEST("the Spelling menu has Correct Spelling as You Type, off",
             off.type == MenuItemType::Checkbox && off.onToggle && off.enabled && !off.checked);
        TEST("and Replacement List...", SpellingEntry("Replacement List...").label == "Replacement List...");
        keys.Type("sentance mfg ");
        TEST("off, everything stays as typed", stays("sentance mfg "));

        if (off.onToggle) off.onToggle(true);
        TEST("switched on, it is remembered", settingsSaved == savedBefore + 1 &&
             ComposeSpelling::Settings().autoCorrect && SpellingEntry("Correct Spelling as You Type").checked);
        plain->SetText("");
        keys.Type("A sentance ");
        TEST("a misspelled word is corrected at the space after it", becomes("A sentence "));
        keys.Type("mfg\n");
        TEST("a word of the replacement list is replaced", becomes("A sentence " + greeting + "\n"));
        keys.Type("> sentance mfg ");
        TEST("neither happens in a quoted line", stays("A sentence " + greeting + "\n> sentance mfg "));

        plain->SetText("");
        keys.Type("sentance ");
        becomes("sentence ");
        keys.Press(UCKeys::Z, "", true);
        TEST("undo brings back what was typed", stays("sentance "));
        service.ClearRejectedAutoCorrections();

        // A window opened later follows, as one opened after a restart does.
        service.SetAutoCorrectEnabled(false);
        auto later = Open(Message("Hello"));
        TEST("a compose window opened later corrects as well", service.IsAutoCorrectEnabled());
        later->view->CloseWithoutAsking();

        const MenuItemData check = SpellingEntry("Check Spelling");
        if (check.onToggle) check.onToggle(false);
        TEST("without checking there is nothing to correct",
             !SpellingEntry("Correct Spelling as You Type").enabled);
        plain->SetText("");
        keys.Type("sentance ");
        TEST("and nothing is", stays("sentance "));
        if (check.onToggle) check.onToggle(true);
        c->view->CloseWithoutAsking();
        PumpUntil(app, [&]() { return c->closed && later->closed; });
    }

    // ----- the subject line -----
    {
        using Ranges = std::vector<std::pair<std::size_t, std::size_t>>;
        TEST("a new subject is the writer's own", ComposeSpelling::AnsweredSubject("Lunch: today", "").empty());
        TEST("the subject answered is not", ComposeSpelling::AnsweredSubject("Re: Lunch (soon)", "Re: Lunch") == (Ranges{ { 0, 9 } }));
        TEST("rewritten, only its mark is not", ComposeSpelling::AnsweredSubject("AW: Dinner", "AW: Lunch") == (Ranges{ { 0, 3 } }));

        Draft d = Message("Hello");
        d.subject = "Fwd: A sentance";
        auto c = Open(d);
        auto* subject = c->Find<UltraCanvasTextInput>("cSubj");
        const Keyboard keys{app, c->window};
        if (subject) {
            TEST("the subject line is checked with the message", subject->IsSpellCheckEnabled());
            // No window manager here: the window is told that it is the active one.
            TEST("it takes the keyboard", DisplayTest::FocusElement(app, c->window, subject->shared_from_this()));
            keys.Press(UCKeys::End);
            keys.Type(" sentance ");
            TEST("a misspelled word is corrected in it, the answered subject is left",
                 PumpUntil(app, [&]() { return subject->GetText() == "Fwd: A sentance sentence "; }));
            keys.Type("sentance");
            TEST("and marked while it is written", PumpUntil(app, [&]() {
                return subject->GetSpellErrors().size() == 1 && subject->GetSpellErrors()[0].startByte == 25; }));
            const MenuItemData check = SpellingEntry("Check Spelling");
            if (check.onToggle) check.onToggle(false);
            TEST("switched off with the message", !subject->IsSpellCheckEnabled() && subject->GetSpellErrors().empty());
            if (check.onToggle) check.onToggle(true);
            TEST("and on again", subject->IsSpellCheckEnabled());
        }
        c->view->CloseWithoutAsking();
        PumpUntil(app, [&]() { return c->closed; });
    }
    {
        Draft d = Message("");
        auto document = PlainBodyToRichDocument("Hello\nQuoted");
        if (document && document->blocks.size() == 2) document->blocks[1].quoteLevel = 1;
        d.richBody = document;
        auto c = Open(d);
        auto* rich = c->Find<UltraCanvasRichTextEdit>("cRich");
        const Keyboard keys{app, c->window};
        if (rich) {
            rich->SetFocus(true);
            PumpUntil(app, [&]() { return rich->IsFocused(); });
            const auto block = [&](int i) { return rich->GetEditor().BlockText(i); };
            keys.Press(UCKeys::Home, "", true);
            keys.Type("sentance ");
            TEST("the formatted editor corrects a misspelled word",
                 PumpUntil(app, [&]() { return block(0) == "sentence Hello"; }));
            keys.Press(UCKeys::End, "", true);
            keys.Type(" sentance mfg ");
            PumpUntil(app, []() { return !UltraCanvasSpellChecker::Instance().HasPendingWork(); });
            PumpUntil(app, [&]() { return block(1) != "Quoted sentance mfg "; });
            TEST("but not in a quoted paragraph", block(1) == "Quoted sentance mfg ");
        }
        c->view->CloseWithoutAsking();
        PumpUntil(app, [&]() { return c->closed; });
    }

    // ----- cloud links -----
    {
        const std::string url = "https://files.example.org/plan.pdf";
        std::tm local{};
        local.tm_year = 127; local.tm_mday = 3; local.tm_hour = 14; local.tm_min = 5; local.tm_isdst = -1;
        const int64_t ends = static_cast<int64_t>(std::mktime(&local));   // 3 January 2027, 14:05 here
        const std::string when = UltraLocalisation::FormatDateTime(
                static_cast<std::time_t>(ends), UltraLocalisation::DateStyle::Long);
        TEST("the end is given with its month as a word and its year",
             when.find("January") != std::string::npos && when.find("2027") != std::string::npos);

        auto c = Open(Message("Hello"));
        auto* plain = c->Find<UltraCanvasTextArea>("cBody");
        c->view->InsertLink("plan.pdf", url);
        TEST("a link without an end is a name and an address", plain->GetText() == "Hello\n\nplan.pdf: " + url + "\n");
        plain->SetText("Hello");
        c->view->InsertLink("plan.pdf", url, ends);
        TEST("one that ends says when, before the address",
             plain->GetText() == "Hello\n\nplan.pdf (link works until " + when + "): " + url + "\n");
        c->view->CloseWithoutAsking();
        PumpUntil(app, [&]() { return c->closed; });

        Draft d = Message("");
        d.richBody = PlainBodyToRichDocument("");
        auto f = Open(d);
        auto* rich = f->Find<UltraCanvasRichTextEdit>("cRich");
        f->view->InsertLink("plan.pdf", url, ends);
        const std::string text = "plan.pdf (link works until " + when + "): ";
        TEST("and so in a formatted message", rich && rich->GetEditor().BlockText(0) == text + url);
        if (rich) {
            const auto& runs = rich->GetDocument()->blocks[0].runs;
            std::string linked;
            for (const auto& run : runs) if (!run.linkTarget.empty()) linked += run.text;
            TEST("where the address alone is the link", linked == url);
        }
        f->view->CloseWithoutAsking();
        PumpUntil(app, [&]() { return f->closed; });
    }

    ComposeSpelling::SetSettings(ComposeSpelling::Settings(), nullptr);
    std::cerr << std::endl << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}

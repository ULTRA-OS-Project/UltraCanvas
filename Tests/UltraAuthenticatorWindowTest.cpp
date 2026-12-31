// Tests/UltraAuthenticatorWindowTest.cpp
// UltraAuthenticator's window and every dialog it has, in every language
// there is a catalogue for:
//
//   - no text is cut off: a line is as wide as its text, a paragraph as tall
//     as its lines, a button holds its label;
//   - nothing lies over anything else, and all of it is in its window (the
//     "Recovery" button lay over the settings icon in German, whose word for
//     it is twice as long);
//   - in German no text is left in English;
//   - the lock screen's way back in, and the window it unlocks;
//   - a camera that fails, told on the camera's own thread, changes the scan
//     dialog on the window's only (it ended the program now and then).
//
// AUTHENTICATOR_TEST_SHOTS=<folder> pauses at each page while an ImageMagick
// `import` writes its picture there, and AUTHENTICATOR_TEST_LANGUAGES="de el"
// takes those languages alone - for looking, not for checking.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.1.0 - the camera that fails
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS

#include "AccountStore.h"
#include "AuthenticatorWindow.h"
#include "DisplayTestSupport.h"
#include "NewVaultDialog.h"
#include "Preferences.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasLabeledToggleBase.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPasswordRuleLegend.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasVideoRecorderElement.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;
using namespace UltraCanvas::Authenticator;

static int testCount = 0;
static int failCount = 0;

static void Test(const std::string& name, bool passed) {
    if (!passed) std::cerr << "FAIL: " << name << std::endl;
    if (!passed) ++failCount;
    ++testCount;
}

namespace {

const std::string kPassword = "a long pass phrase";

class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
    using UltraCanvasApplicationBase::ProcessTimers;
};

// What an element needs for its text, which only it can say.
struct LabelNeeds : UltraCanvasLabel { using UltraCanvasLabel::MeasureOwnContent; };
struct ButtonNeeds : UltraCanvasButton { using UltraCanvasButton::MeasureContentSize; };
struct ToggleNeeds : UltraCanvasLabeledToggleBase { using UltraCanvasLabeledToggleBase::MeasureContentSize; };

UltraCanvasUIElement* Find(UltraCanvasContainer* in, const std::string& id) {
    for (const auto& child : in->GetChildren()) {
        if (child->GetIdentifier() == id) return child.get();
        if (auto* inner = dynamic_cast<UltraCanvasContainer*>(child.get()))
            if (auto* found = Find(inner, id)) return found;
    }
    return nullptr;
}

// One window or dialog, looked at: what is wrong with it, and its texts.
class Look {
public:
    Look(UltraCanvasWindowBase& window) : window_(window) {
        const Rect2Df all(0, 0, static_cast<float>(window.GetWidth()), static_cast<float>(window.GetHeight()));
        Note(window.GetWindowTitle());
        At(window, all);
        for (size_t a = 0; a < leaves_.size(); ++a)
            for (size_t b = a + 1; b < leaves_.size(); ++b)
                if (Overlap(leaves_[a].second, leaves_[b].second)) wrong_ += " " + leaves_[a].first + "/" + leaves_[b].first;
    }
    const std::string& Wrong() const { return wrong_; }
    const std::vector<std::string>& Texts() const { return texts_; }

private:
    static bool Overlap(const Rect2Df& a, const Rect2Df& b) {
        return a.x + a.width > b.x + 1 && b.x + b.width > a.x + 1 && a.y + a.height > b.y + 1 && b.y + b.height > a.y + 1;
    }
    void Note(const std::string& text) {
        if (!text.empty()) texts_.push_back(text);
    }
    void At(UltraCanvasContainer& container, const Rect2Df& in) {
        for (const auto& child : container.GetChildren()) {
            if (!child->IsVisible()) continue;
            const std::string id = child->GetIdentifier();
            const Rect2Df place = child->GetBoundsInWindow();
            if (place.x < in.x - 0.5f || place.y < in.y - 0.5f || place.x + place.width > in.x + in.width + 0.5f ||
                place.y + place.height > in.y + in.height + 0.5f)
                wrong_ += " " + id + ":outside";
            Note(child->GetTooltip());
            // The monogram, and a legend whose lines are its own, are containers
            // too: what is in them is looked at as well.
            if (auto* inner = dynamic_cast<UltraCanvasContainer*>(child.get())) {
                At(*inner, place);
                continue;
            }
            Text(*child, id, place);
            if (id.find("-time") == std::string::npos) leaves_.emplace_back(id, place);
        }
    }
    // Whether the text is cut off.
    void Text(UltraCanvasUIElement& element, const std::string& id, const Rect2Df& place) {
        IRenderContext* ctx = element.GetRenderContext();
        if (auto* label = dynamic_cast<UltraCanvasLabel*>(&element)) {
            Note(label->GetText());
            const float width = place.width - label->GetTotalPaddingHorizontal() - label->GetTotalBorderHorizontal();
            const float height = place.height - label->GetTotalPaddingVertical() - label->GetTotalBorderVertical();
            const Size2Df needs = (label->*(&LabelNeeds::MeasureOwnContent))(width, CSSLayout::LayoutContext{});
            if (needs.width > width + 1 || needs.height > height + 1) wrong_ += " " + id + ":cut";
        } else if (auto* button = dynamic_cast<UltraCanvasButton*>(&element)) {
            Note(button->GetText());
            const Size2Df needs = (button->*(&ButtonNeeds::MeasureContentSize))(ctx);
            if (needs.width > place.width + 1 || needs.height > place.height + 1) wrong_ += " " + id + ":cut";
        } else if (auto* toggle = dynamic_cast<UltraCanvasLabeledToggleBase*>(&element)) {
            Note(toggle->GetText());
            const Size2Df needs = (toggle->*(&ToggleNeeds::MeasureContentSize))(ctx, place.width);
            if (needs.width > place.width + 1 || needs.height > place.height + 1) wrong_ += " " + id + ":cut";
        } else if (auto* legend = dynamic_cast<UltraCanvasPasswordRuleLegend*>(&element)) {
            for (const std::string& rule : legend->GetUnmetRules()) Note(rule);
            if (legend->GetContentHeight() > place.height + 1) wrong_ += " " + id + ":cut";
        } else if (auto* input = dynamic_cast<UltraCanvasTextInput*>(&element)) {
            Note(input->GetPlaceholder());
        } else if (auto* list = dynamic_cast<UltraCanvasDropdown*>(&element)) {
            for (const auto& item : list->GetItems()) Note(item.text);
        } else if (auto* camera = dynamic_cast<UltraCanvasVideoRecorderElement*>(&element)) {
            Note(camera->GetCameraLabel());
        }
    }

    UltraCanvasWindowBase& window_;
    std::vector<std::pair<std::string, Rect2Df>> leaves_;
    std::vector<std::string> texts_;
    std::string wrong_;
};

class Bench {
public:
    Bench(TestApplication& app, AccountStore& store, const std::string& language)
        : app_(app), store_(store), language_(language) {}

    // What the event loop would do between two events, for every window.
    void Frame() {
        for (int i = 0; i < 3; ++i) {
            app_.ProcessPostedTasks();
            for (const auto& window : Windows()) window->UpdateAndRender();
        }
        app_.ProcessPostedTasks();
    }
    // The open ones; a closed one leaves the application's list with the
    // event loop's next turn.
    std::vector<std::shared_ptr<UltraCanvasWindowBase>> Windows() const {
        std::vector<std::shared_ptr<UltraCanvasWindowBase>> open;
        for (const auto& window : app_.GetWindows())
            if (window->GetState() != WindowState::Closed && window->GetState() != WindowState::Closing) open.push_back(window);
        return open;
    }
    UltraCanvasWindowBase& Front() { return *Windows().back(); }
    size_t Open() const { return Windows().size(); }
    template <class T = UltraCanvasUIElement> T* Get(const std::string& id) {
        return dynamic_cast<T*>(Find(&Front(), id));
    }
    bool Press(const std::string& id) {
        auto* button = Get<UltraCanvasButton>(id);
        if (!button || !button->onClick) {
            Test(language_ + ": there is a button " + id, false);
            return false;
        }
        const auto click = button->onClick;   // the press may take the button away
        click();
        Frame();
        return true;
    }
    void Type(const std::string& id, const std::string& text) {
        auto* input = Get<UltraCanvasTextInput>(id);
        Test(language_ + ": there is a field " + id, input != nullptr);
        if (input) input->SetText(text);
    }
    // Looks at the window in front, and keeps its texts.
    void Check(const std::string& page) {
        Frame();
        const Look look(Front());
        Test(language_ + ", " + page + ":" + look.Wrong(), look.Wrong().empty());
        texts_.insert(look.Texts().begin(), look.Texts().end());
        Shot(page);
    }
    // The dialog a button of the window opens, looked at and closed.
    void Dialog(const std::string& opener, const std::string& closer) {
        const size_t before = Open();
        if (!Press(opener)) return;
        Test(language_ + ": " + opener + " opens a dialog", Open() == before + 1);
        if (Open() != before + 1) return;
        Check(opener);
        Press(closer);
        Test(language_ + ": " + closer + " closes it", Open() == before);
    }
    void Shot(const std::string& name) {
        const char* folder = std::getenv("AUTHENTICATOR_TEST_SHOTS");
        if (!folder) return;
        for (int i = 0; i < 2; ++i) {
            for (const auto& window : Windows()) window->RequestRedraw();
            Frame();
        }
        const std::string command =
            "import -window root '" + std::string(folder) + "/" + language_ + "-" + name + ".png'";
        if (std::system(command.c_str()) != 0) std::cerr << "no picture of " << name << std::endl;
    }
    const std::set<std::string>& Texts() const { return texts_; }

    TestApplication& app_;
    AccountStore& store_;
    std::string language_;
    std::set<std::string> texts_;
};

UltraCryptSecureBuffer Buffer(const std::string& text) { return UltraCryptSecureBuffer(text.data(), text.size()); }

// Every page of the app; returns its texts.
std::set<std::string> Pages(TestApplication& app, AccountStore& store, const std::string& folder, const std::string& language) {
    UltraLocalisation::SetLanguage(language);
    Bench bench(app, store, language);

    // The first dialog of all, over no window.
    {
        auto dialog = std::make_shared<NewVaultDialog>();
        dialog->onAccept = [](const std::string&) { return Tr("The key could not be derived from the password - the computer may not have enough free memory for it."); };
        dialog->CreateNewVaultDialog();
        dialog->ShowModal(nullptr);
        bench.Check("new-vault");
        // An error of several lines: the dialog grows with it.
        bench.Type("nv-pw", "one");
        bench.Type("nv-confirm", "one");
        bench.Press("nv-create");
        bench.Check("new-vault-error");
        bench.Press("nv-quit");
    }

    Test(language + ": the vault opens", static_cast<bool>(store.Open(folder + "/vault", Buffer(kPassword))));
    {
        AuthenticatorWindow window(app, store, Preferences{}, folder + "/settings.ini");
        Test(language + ": the window is made", window.Create());
        window.Show();
        bench.Check("window");
        for (const auto& [opener, closer] : std::vector<std::pair<const char*, const char*>>{
                 {"auth-scan", "scan-cancel"}, {"auth-add", "add-cancel"}, {"auth-pw", "cpw-cancel"},
                 {"auth-backup", "bk-cancel"}, {"auth-restore", "bk-cancel"}, {"auth-settings", "set-cancel"},
                 {"auth-recovery", "rec-close"}})
            bench.Dialog(opener, closer);
        // A camera that fails later says so on a thread of its own, and the
        // dialog in the person's language on the window's.
        bench.Press("auth-scan");
        if (auto* camera = bench.Get<UltraCanvasVideoRecorderElement>("scan-preview")) {
            auto* status = bench.Get<UltraCanvasLabel>("scan-status");
            status->SetText("");
            const auto recorder = camera->GetRecorder();
            std::thread([recorder] { recorder->onError("a pipeline's words"); }).join();
            Test(language + ": nothing is changed from the camera's thread", status->GetText().empty());
            bench.Check("camera-failed");
            Test(language + ": the dialog says that there is no camera",
                 status->GetText() == Tr("No camera is available. Read the code from an image or from "
                                         "the screen instead, or type its setup key."));
            // Closed before the word reaches it.
            std::thread([recorder] { recorder->onError("a pipeline's words"); }).join();
        }
        bench.Press("scan-cancel");
        // The cards stand in the order of their names: the counter's first.
        for (const char* card : {"row0", "row1"}) bench.Dialog(std::string(card) + "-edit", "edit-cancel");
        bench.Press("row0-next");
        bench.Press("row1-copy");
        bench.Check("codes");

        // The setup key, once the password is given.
        bench.Press("row1-reveal");
        bench.Check("reveal");
        bench.Type("rev-pw", kPassword);
        bench.Press("rev-ok");
        Test(language + ": the setup key is shown", bench.Get("rev-secret") != nullptr);
        bench.Check("revealed");
        bench.Press("rev-close");

        // Locked, and the way back in.
        bench.Press("auth-lock");
        Test(language + ": Lock locks", store.IsLocked() && bench.Get("lock-pw"));
        bench.Check("lock");
        bench.Dialog("lock-forgot", "rv-close");
        bench.Type("lock-pw", kPassword);
        bench.Press("lock-unlock");
        Test(language + ": the password unlocks", store.IsOpen());
        bench.Check("unlocked");
        bench.Front().Close();
    }
    app.ProcessPostedTasks();
    return bench.Texts();
}

} // namespace

int main() {
    if (!std::getenv("DISPLAY")) {
        if (DisplayTest::DisplayRequired()) {
            std::cerr << "FAIL: a display was required, and there is no DISPLAY" << std::endl;
            return 1;
        }
        std::cerr << "SKIP: whole suite (no DISPLAY)" << std::endl;
        return 0;
    }
    TestApplication app;
    if (!app.Initialize("UltraAuthenticator")) {
        std::cerr << "FAIL: the application would not initialise" << std::endl;
        return 1;
    }

    namespace fs = std::filesystem;
    const fs::path home = fs::temp_directory_path() / ("uc-authenticator-window-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(home);
    const std::string folder = PathToUtf8(home);

    AccountStore store;
    Test("the vault is made", static_cast<bool>(store.Create(folder + "/vault", Buffer(kPassword))));
    std::string key;
    for (const char* uri : {"otpauth://totp/Globex:alice@example.com?secret=GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ&issuer=Globex",
                            "otpauth://hotp/Acme:bob?secret=GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ&issuer=Acme&counter=3"})
        Test(std::string("the account is added: ") + uri, static_cast<bool>(store.AddFromUri(uri, key)));
    Test("recovery is turned on", static_cast<bool>(store.EnableRecovery(Buffer(kPassword), Buffer(std::string(32, 'k')), "", "")));
    store.Close();

    std::vector<std::string> languages = UltraLocalisation::AvailableLanguages();
    Test("the shipped languages are found", languages.size() >= 30);
    if (const char* some = std::getenv("AUTHENTICATOR_TEST_LANGUAGES")) {
        std::istringstream words(some);
        languages.assign(std::istream_iterator<std::string>(words), {});
    }
    const std::set<std::string> english = Pages(app, store, folder, "en");
    for (const std::string& language : languages) {
        if (language == "en") continue;
        const std::set<std::string> texts = Pages(app, store, folder, language);
        if (language != "de") continue;
        // The names of things, and what both languages write alike.
        const std::set<std::string> alike = {"Acme", "Globex", "Globex — alice@example.com", "alice@example.com", "you@example.com", "Name", "System"};
        for (const std::string& text : texts) {
            // A code, a number, a key's shape or an algorithm's name is no word in any language.
            const bool word = std::any_of(text.begin(), text.end(), [](unsigned char c) { return std::islower(c); });
            if (!word || text.rfind("UltraAuthenticator", 0) == 0) continue;
            Test("in German, still English: " + text, !english.count(text) || alike.count(text));
        }
    }

    std::error_code ignored;
    fs::remove_all(home, ignored);
    std::cerr << "\n   " << (testCount - failCount) << "/" << testCount << " passed, " << languages.size() << " languages" << std::endl;
    return failCount == 0 ? 0 : 1;
}

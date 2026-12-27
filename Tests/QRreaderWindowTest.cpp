// Tests/QRreaderWindowTest.cpp
// QRreader's window, in the form of a desktop and in that of a phone.
//
//   - a desktop's start page: the place to drop a picture, its two buttons;
//   - a phone's: scanning first, and nothing about dropping;
//   - upright the words are under the symbol, sideways beside it, and on the
//     smallest phone all of it still fits, each part clear of the next;
//   - its buttons are large enough for a finger;
//   - in every language there is a catalogue for, nothing is cut off on the
//     smallest phones, on the start page and beside a picture;
//   - a picture another app hands over is read, whether it comes before
//     there is a window for it or while one is open
//     (UltraCanvasApplicationBase::DeliverOpenFiles);
//   - "Scan with the camera", and a tap on the symbol, open the camera's page;
//   - the back key (the window's close) goes to the start page first.
//
// QRREADER_TEST_SHOTS=<folder> pauses at each page while an ImageMagick
// `import` writes its picture there - for looking, not for checking.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS

#include "DisplayTestSupport.h"
#include "ui/QRViewfinder.h"
#include "ui/QRreaderWindow.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <chrono>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;
using QRreader::QRreaderForm;

static int testCount = 0;
static int failCount = 0;

static void Test(const std::string& name, bool passed) {
    std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl;
    if (!passed) ++failCount;
    ++testCount;
}

namespace {

class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
    using UltraCanvasApplicationBase::ProcessTimers;
};

UltraCanvasUIElement* Find(UltraCanvasContainer* in, const std::string& id) {
    for (const auto& child : in->GetChildren()) {
        if (child->GetIdentifier() == id) return child.get();
        if (auto* inner = dynamic_cast<UltraCanvasContainer*>(child.get()))
            if (auto* found = Find(inner, id)) return found;
    }
    return nullptr;
}

struct Bench {
    TestApplication& app;
    QRreader::QRreaderWindow reader;

    Bench(TestApplication& a, QRreaderForm form) : app(a), reader(a, form) {
        reader.Create();
        reader.Show();
        Frame();
    }
    // What the event loop would do between two events.
    void Frame() {
        for (int i = 0; i < 3; ++i) {
            app.ProcessPostedTasks();
            reader.Window()->UpdateAndRender();
        }
        app.ProcessPostedTasks();
    }
    bool Until(const std::function<bool()>& done) {
        for (int i = 0; i < 500 && !done(); ++i) {
            app.ProcessPostedTasks();
            app.ProcessTimers();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return done();
    }
    template <typename T = UltraCanvasUIElement> T* Get(const std::string& id) {
        return dynamic_cast<T*>(Find(reader.Window(), id));
    }
    bool Shown(const std::string& id) {
        auto* element = Get(id);
        return element && element->IsVisible();
    }
    Rect2Df Place(const std::string& id) {
        auto* element = Get(id);
        return element ? element->GetBoundsInWindow() : Rect2Df{};
    }
    // What a phone of another size, or turned, tells the window.
    void Resize(int width, int height) {
        reader.Window()->SetWindowSize(width, height);
        reader.Window()->onWindowResize(width, height);
        Frame();
    }
    bool ReadPoster() {
        return Until([this] { return Get("qr.card0") != nullptr; });
    }
    void Shot(const std::string& name) {
        const char* folder = std::getenv("QRREADER_TEST_SHOTS");
        if (!folder) return;
        for (int i = 0; i < 2; ++i) {
            reader.Window()->RequestRedraw();
            Frame();
        }
        const std::string command = "import -window root '" + std::string(folder) + "/" + name + ".png'";
        if (std::system(command.c_str()) != 0) std::cerr << "no picture of " << name << std::endl;
    }
};

bool IsUnder(const Rect2Df& lower, const Rect2Df& upper) { return lower.y >= upper.y + upper.height - 0.5f; }
bool Inside(const Rect2Df& in, float width, float height) {
    return in.width > 0 && in.height > 0 && in.x >= 0 && in.y >= 0 && in.x + in.width <= width + 0.5f &&
           in.y + in.height <= height + 0.5f;
}
bool ForFinger(const Rect2Df& place) { return place.width >= 44 && place.height >= 44; }

const std::string kPoster = QRREADER_TEST_POSTER;

} // namespace

static void TestDesktop(TestApplication& app) {
    Bench b(app, QRreaderForm::Desktop);
    Test("a desktop starts with the place to drop a picture", b.Shown("qr.start") && b.Shown("qr.frame"));
    Test("and its two buttons, no camera", b.Shown("qr.start.open") && b.Shown("qr.start.paste") && !b.Get("qr.start.scan"));
    b.Shot("desktop-start");
    b.reader.OpenFiles({kPoster});
    Test("a picture is read", b.ReadPoster());
    b.Frame();
    Test("its page says the site", b.Get<UltraCanvasButton>("qr.card0.open") != nullptr);
    b.Shot("desktop-read");
}

static void TestPhone(TestApplication& app) {
    // Before the window: a phone starts QRreader with the picture.
    UltraCanvasApplicationBase::DeliverOpenFiles({kPoster});
    app.ProcessPostedTasks();
    Bench b(app, QRreaderForm::Phone);
    Test("the picture it was started with is read", b.ReadPoster());
    b.Frame();
    const Rect2Df copy = b.Place("qr.card0.copy"), open = b.Place("qr.card0.open"), card = b.Place("qr.card0");
    Test("the card's buttons are for a finger", ForFinger(copy) && ForFinger(open));
    Test("and lie inside it, side by side", open.x >= copy.x + copy.width && open.x + open.width <= card.x + card.width);
    Test("upright the codes are under the picture", IsUnder(b.Place("qr.found"), b.Place("qr.picture.frame")));
    b.Shot("phone-read");
    b.Resize(800, 400);
    Test("sideways beside it", b.Place("qr.found").x >= b.Place("qr.picture.frame").x + b.Place("qr.picture.frame").width);
    b.Shot("phone-read-sideways");
    b.Resize(400, 800);

    // The back key.
    Test("back goes to the start page", !b.reader.Window()->onWindowClosing());
    b.Frame();
    Test("which is shown", b.Shown("qr.start") && !b.Shown("qr.read"));
    Test("it scans, and says nothing of dropping",
         b.Shown("qr.start.scan") && b.Get<UltraCanvasLabel>("qr.headline")->GetText() == "Scan a QR code");
    b.Shot("phone-start");
    for (const auto& [width, height] : std::vector<std::pair<int, int>>{{400, 800}, {320, 568}, {800, 400}, {568, 320}}) {
        b.Resize(width, height);
        const std::string size = std::to_string(width) + "x" + std::to_string(height) + ": ";
        bool all = true;
        for (const char* id : {"qr.frame", "qr.headline", "qr.start.scan", "qr.start.open", "qr.start.paste", "qr.promise"})
            all = all && Inside(b.Place(id), static_cast<float>(width), static_cast<float>(height));
        Test(size + "everything is in the window", all);
        const Rect2Df frame = b.Place("qr.frame"), headline = b.Place("qr.headline"), scan = b.Place("qr.start.scan");
        Test(size + "the symbol and the words", width > height ? headline.x >= frame.x + frame.width : IsUnder(headline, frame));
        Test(size + "one below the other", IsUnder(scan, headline) && IsUnder(b.Place("qr.start.open"), scan) &&
                                           IsUnder(b.Place("qr.promise"), b.Place("qr.start.open")) &&
                                           IsUnder(b.Place("qr.promise"), frame));
        Test(size + "for a finger", ForFinger(scan) && ForFinger(b.Place("qr.start.open")) && ForFinger(b.Place("qr.start.paste")));
        b.Shot("phone-start-" + std::to_string(width));
    }
    b.Resize(400, 800);

    // Another app hands a picture over while QRreader runs.
    UltraCanvasApplicationBase::DeliverOpenFiles({kPoster});
    Test("a picture from another app is read at once", b.Until([&] { return b.Shown("qr.read"); }) && b.ReadPoster());
    b.reader.Window()->onWindowClosing();
    b.Frame();

    // The camera's page. Whether it opens is this machine's matter.
    b.Get<UltraCanvasButton>("qr.start.scan")->onClick();
    b.Frame();
    Test("Scan opens the camera's page", b.Shown("qr.camera") && !b.Shown("qr.start"));
    b.Until([&] { return !b.Get<UltraCanvasLabel>("qr.camera.note")->GetText().empty(); });
    b.Frame();
    Test("which says what to do, or what is wrong",
         Inside(b.Place("qr.camera.note"), 400, 800) && IsUnder(b.Place("qr.camera.note"), b.Place("qr.camera.frame")));
    b.Shot("phone-camera");
    Test("back leaves it", !b.reader.Window()->onWindowClosing());
    b.Frame();
    Test("for the start page", b.Shown("qr.start") && !b.Shown("qr.camera"));
    b.Get<QRreader::QRViewfinder>("qr.frame")->onTap();
    b.Frame();
    Test("a tap on the symbol scans too", b.Shown("qr.camera"));
}

// The words are longer in some languages, and a small phone has 320 points:
// nothing may stick out of the window, on any page.
static void TestLanguages(TestApplication& app) {
    int languages = 0;
    std::string cut;
    for (const std::string& language : UltraLocalisation::AvailableLanguages()) {
        UltraLocalisation::SetLanguage(language);
        ++languages;
        Bench b(app, QRreaderForm::Phone);
        const auto fits = [&](std::initializer_list<const char*> ids) {
            for (const auto& [width, height] : std::vector<std::pair<int, int>>{{320, 568}, {360, 640}, {568, 320}}) {
                b.Resize(width, height);
                for (const char* id : ids) {
                    if (Inside(b.Place(id), static_cast<float>(width), static_cast<float>(height))) continue;
                    cut += " " + language + ":" + id + "@" + std::to_string(width);
                }
                // The promise is at the foot: what reaches it is cut off there
                if (b.Shown("qr.start") && !IsUnder(b.Place("qr.promise"), b.Place("qr.start.paste")))
                    cut += " " + language + ":qr.start.paste/promise@" + std::to_string(width);
                b.Shot("fit-" + language + "-" + (b.Shown("qr.read") ? "read-" : "start-") + std::to_string(width));
            }
        };
        fits({"qr.frame", "qr.headline", "qr.more", "qr.start.scan", "qr.start.open", "qr.start.paste", "qr.promise"});
        b.reader.OpenFiles({kPoster});
        b.ReadPoster();
        fits({"qr.back", "qr.read.scan", "qr.picture.frame", "qr.found", "qr.card0.copy", "qr.card0.open"});
    }
    if (!cut.empty()) std::cerr << "  cut off:" << cut << std::endl;
    Test("in every language (" + std::to_string(languages) + ") all of it is in a small phone's window",
         languages >= 30 && cut.empty());
}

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
    if (!app.Initialize("QRreader")) {
        std::cerr << "FAIL: the application would not initialise" << std::endl;
        return 1;
    }
    // The checks read the English texts.
    if (!std::getenv("QRREADER_TEST_SHOTS")) UltraLocalisation::SetLanguage("en");
    TestDesktop(app);
    TestPhone(app);
    TestLanguages(app);
    std::cerr << "\n   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}

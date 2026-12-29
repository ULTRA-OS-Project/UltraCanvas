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
//   - the back key (the window's close) goes to the start page first;
//   - with a camera of the test's own, which looks at a small code in a dark
//     room: its light and its zoom are offered, where it has them; two
//     fingers zoom between the steps; another app in front keeps both; and
//     the code is read once it is lit and near.
//
// QRREADER_TEST_SHOTS=<folder> pauses at each page while an ImageMagick
// `import` writes its picture there - for looking, not for checking.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.1.0 - the camera's light and zoom
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS

#include "../UltraCanvas/libspecific/Video/IVideoBackend.h"
#include "DisplayTestSupport.h"
#include "ui/QRViewfinder.h"
#include "ui/QRreaderWindow.h"

#include "Plugins/QRCode/UltraCanvasQRCode.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasVideoRecorderElement.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <chrono>
#include <cmath>
#include <cstdint>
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

// What the test's camera looks at: a white wall in the dark with a QR code on
// it, so far away that a square of it is less than a pixel.
struct Room {
    double maxZoom = 8.0;
    bool hasTorch = true;
    // Of the camera, as it was last told
    double zoom = 1.0;
    bool torch = false;
    bool open = false;
};

class RoomCamera : public IVideoCaptureSession {
public:
    RoomCamera(Room& room, const VideoCaptureParams& params) : room_(room), params_(params) {}
    ~RoomCamera() override { Close(); }

    bool Open() override {
        room_.open = true;
        room_.zoom = 1.0;
        room_.torch = false;
        Look();
        return true;
    }
    void Close() override { room_.open = room_.torch = false; }
    bool IsOpen() const override { return room_.open; }
    bool Start() override { return false; }
    bool Pause() override { return false; }
    bool Resume() override { return false; }
    bool Stop() override { return false; }
    double GetElapsed() const override { return 0.0; }
    const VideoCaptureParams& GetParams() const override { return params_; }

    bool HasTorch() const override { return room_.hasTorch; }
    bool SetTorch(bool on) override {
        room_.torch = on;
        Look();
        return true;
    }
    double GetMaxZoom() const override { return room_.maxZoom; }
    bool SetZoom(double factor) override {
        room_.zoom = factor;
        Look();
        return true;
    }

private:
    void Look() {
        constexpr int kWidth = 720, kHeight = 1280;
        static const QRCodeData code = QRCodeUtils::GenerateQRCode("https://www.example.com/far", QRErrorCorrection::Low);
        const double square = 0.7 * room_.zoom;
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(kWidth) * kHeight * 4);
        for (int y = 0; y < kHeight; ++y) {
            for (int x = 0; x < kWidth; ++x) {
                const int column = static_cast<int>(std::floor((x + 0.5 - kWidth / 2.0) / square + code.size / 2.0));
                const int row = static_cast<int>(std::floor((y + 0.5 - kHeight / 2.0) / square + code.size / 2.0));
                const bool dark = code.IsDark(column, row);
                std::uint8_t* pixel = &pixels[(static_cast<std::size_t>(y) * kWidth + x) * 4];
                pixel[0] = pixel[1] = pixel[2] = !room_.torch ? 6 : dark ? 30 : 225;
                pixel[3] = 255;
            }
        }
        if (onPreviewFrame) onPreviewFrame(UCVideoFrame::FromRGBA(pixels.data(), kWidth, kHeight));
    }

    Room& room_;
    VideoCaptureParams params_;
};

class RoomBackend : public IVideoBackend {
public:
    explicit RoomBackend(Room& room) : room_(room) { SetCameraBackend(this); }
    ~RoomBackend() override { SetCameraBackend(nullptr); }
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::string GetName() const override { return "room"; }
    std::vector<VideoDeviceInfo> ListCameras() override { return {}; }
    VideoDeviceInfo GetDefaultCamera() override { return {}; }
    CameraPermission GetCameraPermission() override { return CameraPermission::Granted; }
    void RequestCameraPermission(std::function<void(bool)> answer) override { answer(true); }
    std::unique_ptr<IVideoDecodeSession> OpenDecoder(const std::string&, const VideoDecodeOptions&) override { return nullptr; }
    std::unique_ptr<IVideoCaptureSession> OpenCapture(const VideoCaptureParams& params) override {
        return std::make_unique<RoomCamera>(room_, params);
    }

private:
    Room& room_;
};

// Two fingers on the camera's picture, put down and moved to `scale` times
// their distance.
void Pinch(UltraCanvasUIElement* on, float scale) {
    UCEvent event;
    event.touchPointCount = 2;
    event.type = UCEventType::TouchStart;
    on->OnEvent(event);
    event.type = UCEventType::PinchZoom;
    for (const float now : {1.0f, (1.0f + scale) / 2.0f, scale}) {
        event.scale = now;
        on->OnEvent(event);
    }
    event.type = UCEventType::TouchEnd;
    event.touchPointCount = 1;
    on->OnEvent(event);
}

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

static void TestLightAndZoom(TestApplication& app) {
    Room room;
    RoomBackend camera(room);
    Bench b(app, QRreaderForm::Phone);
    const auto scan = [&] {
        b.Get<UltraCanvasButton>("qr.start.scan")->onClick();
        b.Frame();
    };
    // Long enough for a frame to be looked at, had it a code to show
    const auto looksOn = [&] {
        b.Until([turns = 0]() mutable { return ++turns > 60; });
        return b.Shown("qr.camera");
    };
    scan();
    auto* zoom = b.Get<UltraCanvasSegmentedControl>("qr.camera.zoom");
    auto* light = b.Get<UltraCanvasButton>("qr.camera.light");
    auto* view = b.Get<UltraCanvasVideoRecorderElement>("qr.camera.view");
    const auto steps = [&] {
        std::string all;
        for (int i = 0; i < zoom->GetSegmentCount(); ++i)
            all += (i == zoom->GetSelectedIndex() ? "[" : " ") + zoom->GetSegmentText(i) + (i == zoom->GetSelectedIndex() ? "]" : " ");
        return all;
    };
    const auto at = [&](double factor) { return std::abs(room.zoom - factor) < 0.01; };
    Test("the camera's zoom and light are offered", b.Shown("qr.camera.tools") && zoom->IsVisible() && light->IsVisible());
    Test("the zoom in three steps, at the first", steps() == "[1×] 2×  4× " && at(1));
    for (const auto& [width, height] : std::vector<std::pair<int, int>>{{400, 800}, {320, 568}, {800, 400}, {568, 320}}) {
        b.Resize(width, height);
        const std::string size = std::to_string(width) + "x" + std::to_string(height) + ": ";
        bool all = true;
        for (const char* id : {"qr.camera.frame", "qr.camera.note", "qr.camera.zoom", "qr.camera.light"})
            all = all && Inside(b.Place(id), static_cast<float>(width), static_cast<float>(height));
        const Rect2Df frame = b.Place("qr.camera.frame"), z = b.Place("qr.camera.zoom"), l = b.Place("qr.camera.light");
        Test(size + "the camera's page is in the window", all);
        Test(size + "the picture is the largest on it", frame.width * frame.height > 0.38f * static_cast<float>(width * height));
        Test(size + "the zoom and the light clear of it", width > height ? z.x >= frame.x + frame.width : IsUnder(z, frame));
        Test(size + "for a finger, side by side", z.width >= 3 * 44 && z.height >= 44 && ForFinger(l) && l.x >= z.x + z.width);
        b.Shot("phone-camera-" + std::to_string(width));
    }
    b.Resize(400, 800);

    Pinch(view, 2.6f);
    Test("two fingers zoom", at(2.6) && steps() == " 1× [2.6×] 4× ");
    Pinch(view, 20.0f);
    Test("not without end", at(8) && steps() == " 1×  2× [8×]");
    zoom->onSegmentClick(2);
    Test("a tap on a step goes to it", at(4) && steps() == " 1×  2× [4×]");
    zoom->SetSelectedIndex(1);
    Test("as the arrow keys do", at(2) && steps() == " 1× [2×] 4× ");
    Pinch(view, 0.1f);
    Test("and two fingers back", at(1) && steps() == "[1×] 2×  4× ");

    Test("in the dark nothing is read", looksOn());
    Test("the light is off", !room.torch && !light->IsPressed());
    light->DoAccessibleAction();
    Test("its button turns it on", room.torch && light->IsPressed());
    b.Shot("phone-camera-light");
    Test("too far away nothing is read either", looksOn());

    Pinch(view, 1.2f);
    b.reader.Window()->onWindowBlur();
    b.Frame();
    Test("with another app in front the camera is closed, and dark", !room.open && !room.torch);
    b.reader.Window()->onWindowFocus();
    b.Frame();
    Test("after it the light and the zoom are as they were", room.open && room.torch && at(1.2) && light->IsPressed() &&
                                                            steps() == "[1.2×] 2×  4× ");

    zoom->onSegmentClick(2);
    Test("lit and near, the code is read", b.Until([&] { return b.Get("qr.card0") != nullptr; }) && b.Shown("qr.read"));
    b.Frame();
    Test("and the camera closed, its light out", !room.open && !room.torch);
    b.Shot("phone-camera-read");
    b.reader.Window()->onWindowClosing();
    b.Frame();
    scan();
    Test("the next scan starts without", b.Shown("qr.camera") && room.open && !room.torch && at(1) &&
                                         !light->IsPressed() && steps() == "[1×] 2×  4× ");
    b.reader.Window()->onWindowClosing();
    b.Frame();

    room.maxZoom = 3.0;
    room.hasTorch = false;
    scan();
    Test("a camera with less zoom and no light shows so", steps() == "[1×] 2× " && zoom->IsVisible() && !light->IsVisible());
    b.reader.Window()->onWindowClosing();
    b.Frame();
    const float before = b.Place("qr.camera.frame").height;
    room.maxZoom = 1.0;
    scan();
    Test("one with neither shows neither", !b.Shown("qr.camera.tools"));
    Test("and has the room for its picture", b.Place("qr.camera.frame").height > before);
    Pinch(view, 3.0f);
    Test("where two fingers do nothing", at(1));
}

// The words are longer in some languages, and a small phone has 320 points:
// nothing may stick out of the window, on any page.
static void TestLanguages(TestApplication& app) {
    Room room;
    RoomBackend camera(room);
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
                b.Shot("fit-" + language + "-" + (b.Shown("qr.read") ? "read-" : b.Shown("qr.camera") ? "camera-" : "start-") + std::to_string(width));
            }
        };
        fits({"qr.frame", "qr.headline", "qr.more", "qr.start.scan", "qr.start.open", "qr.start.paste", "qr.promise"});
        b.reader.OpenFiles({kPoster});
        b.ReadPoster();
        fits({"qr.back", "qr.read.scan", "qr.picture.frame", "qr.found", "qr.card0.copy", "qr.card0.open"});
        b.Get<UltraCanvasButton>("qr.read.scan")->onClick();
        fits({"qr.camera.back", "qr.camera.frame", "qr.camera.note", "qr.camera.zoom", "qr.camera.light"});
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
    TestLightAndZoom(app);
    TestLanguages(app);
    std::cerr << "\n   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}

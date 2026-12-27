// Tests/MediaViewerPhoneLayoutTest.cpp
// The media viewer's layout for a phone (SetPhoneLayout), and its window
// opened that way (MediaViewerWindowOptions::phoneLayout).
//
// Every press goes through the application's own dispatch, marked as a
// finger's, as a phone's backend delivers it:
//   - the header with Back, the caption and the menu stands above the
//     picture and the bar below it, every button 44 points at least, and the
//     path bar and the toolbar are gone; switched off, they are back;
//   - the caption is the file's name and number, or what the host says;
//   - a tap on the picture hides both bars and another brings them back; a
//     swipe and a double tap leave them as they are;
//   - over a file that is no picture they are not left hidden;
//   - a slide show from the menu runs without them, and the tap that pauses
//     it brings them back;
//   - Back closes the window, after the button is done with its click.
//
// MEDIAVIEWER_TEST_SHOT=<folder> writes pictures of it (with ImageMagick's
// `import`) - for looking, not for checking.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasMediaViewerWindow.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasWindow.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;
int g_checks = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << std::endl;
    ++g_checks;
    if (!condition) ++g_failures;
}

class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
    using UltraCanvasApplicationBase::ProcessTimers;
};

int Skip(const std::string& why) {
    if (DisplayTest::DisplayRequired()) {
        std::cout << "FAIL: a display was required, and " << why << "\n";
        return 1;
    }
    std::cout << "SKIP: " << why << "\n";
    return 0;
}

// A photo of one colour with a lighter band, as a PPM.
std::string WritePhoto(const fs::path& folder, int number, int w, int h) {
    const fs::path path = folder / ("photo" + std::to_string(number) + ".ppm");
    std::ofstream out(path, std::ios::binary);
    out << "P6\n" << w << " " << h << "\n255\n";
    const unsigned char base[3] = { static_cast<unsigned char>(60 + number * 37 % 150),
                                    static_cast<unsigned char>(60 + number * 71 % 150),
                                    static_cast<unsigned char>(60 + number * 113 % 150) };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (const unsigned char c : base)
                out.put(static_cast<char>(y / 40 % 5 == number % 5 ? c + 40 : c));
    return PathToUtf8(path);
}

struct Bench {
    TestApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;
    std::shared_ptr<UltraCanvasMediaViewer> viewer;

    UltraCanvasMediaSurface& Surface() {
        return *dynamic_cast<UltraCanvasMediaSurface*>(viewer->FindChildById("MV_Surface"));
    }
    double Slide() { return Surface().GetSlideOffset(); }

    void Pump(int ms) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        do {
            app.ProcessPostedTasks();
            app.ProcessTimers();
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        } while (std::chrono::steady_clock::now() < end);
    }
    bool Until(const std::function<bool()>& done, int ms = 5000) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (!done() && std::chrono::steady_clock::now() < end) Pump(4);
        return done();
    }
    void Frame() {
        for (int i = 0; i < 2; ++i) window->UpdateAndRender();
    }
    void Send(UCEventType type, Point2Di at, bool finger = true, int fingers = 1) {
        UCEvent e;
        e.type = type;
        e.button = UCMouseButton::Left;
        e.fromTouch = finger;
        e.touchPointCount = finger ? fingers : 0;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointerWindow = e.pointer = e.pointerGlobal = at;
        app.DispatchEvent(e);
    }
    void Tap(Point2Di at) {
        Send(UCEventType::MouseDown, at);
        Send(UCEventType::MouseUp, at);
        Pump(30);
        Frame();
    }
    void Swipe(Point2Di from, int dx) {
        Send(UCEventType::MouseDown, from);
        for (int i = 1; i <= 10; ++i) {
            Pump(8);
            Send(UCEventType::MouseMove, Point2Di(from.x + dx * i / 10, from.y));
        }
        Pump(80);
        Send(UCEventType::MouseUp, Point2Di(from.x + dx, from.y));
        Settled();
        Frame();
    }
    Rect2Df Box(const std::string& id) {
        const auto e = viewer->FindChildById(id);
        return e && e->IsVisible() ? e->GetBoundsInWindow() : Rect2Df();
    }
    Point2Di Middle(const std::string& id) {
        const Rect2Df b = Box(id);
        return Point2Di(static_cast<int>(b.x + b.width / 2), static_cast<int>(b.y + b.height / 2));
    }
    bool Shown(const std::string& id) { return Box(id).height > 0; }
    bool Bars() { return Shown("MV_PhoneHeader") && Shown("MV_Bottom"); }
    std::string Text(const std::string& id) {
        const auto* label = dynamic_cast<UltraCanvasLabel*>(viewer->FindChildById(id));
        return label && label->IsVisible() ? label->GetText() : std::string();
    }
    UltraCanvasMenu* Menu() {
        auto* popup = window->GetActivePopupElement();
        return popup ? dynamic_cast<UltraCanvasMenu*>(popup->element) : nullptr;
    }
    void Shot(const std::string& name) {
        const char* folder = std::getenv("MEDIAVIEWER_TEST_SHOT");
        if (!folder) return;
        for (int i = 0; i < 3; ++i) {
            window->RequestRedraw();
            Frame();
            Pump(20);
        }
        // Reading a pixel back waits until the display has drawn it.
        Color read;
        window->GetPixelColor(0, 0, read);
        const std::string command = "import -window root '" + std::string(folder) + "/" + name + ".png'";
        if (std::system(command.c_str()) != 0) std::cout << "  (no picture: " << command << ")\n";
    }
    bool Settled() {
        return Until([this] { return Slide() == 0.0; }, 2000);
    }
};

} // namespace

int main() {
    std::cout << "MediaViewerPhoneLayoutTest\n";
    if (!std::getenv("DISPLAY")) return Skip("there is no DISPLAY");
    TestApplication app;
    if (!app.Initialize("MediaViewerPhoneLayoutTest")) return Skip("the application would not initialise");

    // As on a phone, where one window has the screen.
    UltraCanvasWindowBase::SetPopupsInOwnWindows(false);

    const fs::path folder = fs::temp_directory_path() /
            ("mediaviewer-phone-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    std::vector<std::string> files;
    for (int i = 0; i < 3; ++i) files.push_back(WritePhoto(folder, i, i % 2 ? 600 : 300, i % 2 ? 300 : 500));
    {
        std::ofstream note(folder / "zz.txt");
        note << "no picture\n";
    }
    files.push_back(PathToUtf8(folder / "zz.txt"));

    // A phone's window: the viewer opens over it, at its size.
    WindowConfig cfg;
    cfg.title = "MediaViewerPhoneLayoutTest";
    cfg.width = 360;
    cfg.height = 780;
    auto host = CreateWindow(cfg);
    if (!host) return Skip("the window could not be created");
    host->Show();
    UltraCanvasMediaViewerWindow viewerWindow;
    MediaViewerWindowOptions options;
    options.phoneLayout = true;
    options.fileCount = files.size();
    options.fileIndex = 1;
    options.requestFile = [&files](size_t i, std::function<void(const std::string&)> ready) { ready(files[i]); };
    if (!viewerWindow.Show(files[1], host.get(), options)) return Skip("the viewer's window could not be created");
    UltraCanvasMediaViewer* viewer = viewerWindow.GetViewer();
    Bench b{ app, std::static_pointer_cast<UltraCanvasWindow>(viewer->GetWindow()->shared_from_this()),
             std::static_pointer_cast<UltraCanvasMediaViewer>(viewer->shared_from_this()) };
    b.Until([&] { b.Frame(); return !viewer->IsLoading() && viewer->GetCount() == files.size(); });
    b.Frame();
    auto index = [&] { return static_cast<int>(viewer->GetCurrentIndex()); };

    std::cout << "\nThe layout\n";
    b.Shot("phone");
    Check(b.window->GetWidth() == 360, "the window is as narrow as the phone's");
    Check(b.Bars(), "a header above the picture and a bar under it");
    Check(!b.Shown("MV_Toolbar") && !b.Shown("MV_Breadcrumb"), "no toolbar and no path bar");
    const Rect2Df header = b.Box("MV_PhoneHeader"), below = b.Box("MV_Bottom"), picture = b.Box("MV_Surface");
    Check(header.y == 0 && header.width == 360 && picture.y == header.height &&
          below.y == picture.y + picture.height && below.y + below.height == 780,
          "from edge to edge, the picture between them");
    Check(header.height == below.height, "equally high, so the picture's middle stays when they go");
    bool large = true;
    for (const char* id : { "MV_Back", "MV_More", "MV_Details" }) {
        const Rect2Df box = b.Box(id);
        large = large && box.width >= 44 && box.height >= 44 && box.x >= 0 && box.x + box.width <= 360;
    }
    Check(large, "Back, the menu and Details are large enough for a finger, and inside the window");
    Check(b.Box("MV_Back").x < 10 && b.Box("MV_More").x > 300, "Back at the left, the menu at the right");
    Check(b.Text("MV_CaptionTitle") == "photo1.ppm" && b.Text("MV_CaptionDetail") == "2 / 4",
          "the caption: the file's name over its number");

    const auto points = [&viewer](const char* id) {
        return dynamic_cast<UltraCanvasLabel*>(viewer->FindChildById(id))->GetStyle().fontStyle.fontSize;
    };
    Check(std::abs(points("MV_CaptionTitle") - UltraCanvasTheme::Current().FontSize(ThemeTextRole::Caption)) < 0.01 &&
          std::abs(points("MV_CaptionDetail") - UltraCanvasTheme::Current().FontSize(ThemeTextRole::Small)) < 0.01,
          "in the theme's text sizes");

    std::cout << "\nThe caption\n";
    viewer->SetCaptionProvider([](size_t i) {
        return UltraCanvasMediaViewer::Caption{ "Day " + std::to_string(i), i == 2 ? "" : "16:42" };
    });
    Check(b.Text("MV_CaptionTitle") == "Day 1" && b.Text("MV_CaptionDetail") == "16:42", "is the host's, if it has one");
    b.Swipe(b.Middle("MV_Surface"), -180);
    Check(index() == 2 && b.Text("MV_CaptionTitle") == "Day 2", "and follows a swipe");
    Check(b.Text("MV_CaptionDetail").empty(), "without a second line where there is none");
    Check(b.Bars(), "a swipe leaves the bars alone");
    viewer->SetCaptionProvider(nullptr);
    Check(b.Text("MV_CaptionTitle") == "photo2.ppm", "without the host's, the name is back");

    std::cout << "\nA tap\n";
    b.Tap(b.Middle("MV_Surface"));
    Check(!b.Shown("MV_PhoneHeader") && !b.Shown("MV_Bottom") && viewer->ArePhoneBarsHidden(), "hides both bars");
    Check(b.Box("MV_Surface").height == 780, "the picture has the whole window");
    b.Shot("tapped");
    b.Swipe(b.Middle("MV_Surface"), 180);
    Check(index() == 1 && !b.Bars(), "they stay hidden over the next picture");
    b.Tap(b.Middle("MV_Surface"));
    Check(b.Bars() && index() == 1, "a second tap brings them back");
    b.Send(UCEventType::MouseDown, b.Middle("MV_Surface"));
    b.Send(UCEventType::MouseUp, b.Middle("MV_Surface"), true, 2);
    b.Pump(30);
    Check(b.Bars(), "a second finger beside the first is no tap");
    b.Surface().ZoomBy(2.0);
    const Point2Di mid = b.Middle("MV_Surface");
    b.Tap(mid);
    b.Send(UCEventType::MouseDoubleClick, mid);
    b.Send(UCEventType::MouseUp, mid);
    b.Frame();
    Check(b.Surface().IsAutoFit() && b.Bars(), "a double tap fits the picture and leaves the bars");
    b.Tap(mid);
    viewer->GoTo(3, false);
    b.Frame();
    Check(viewer->GetCurrentPath() == files[3] && b.Bars(), "over a file that is no picture they are back");
    viewer->GoTo(1, false);
    b.Frame();

    std::cout << "\nDetails and the menu\n";
    b.Tap(b.Middle("MV_Details"));
    Check(viewer->IsDetailsVisible() && b.Bars(), "Details opens");
    b.Shot("details");
    b.Tap(b.Middle("MV_Details"));
    Check(!viewer->IsDetailsVisible(), "and closes with its button");
    b.Tap(b.Middle("MV_More"));
    UltraCanvasMenu* menu = b.Menu();
    Check(menu != nullptr, "the button at the right opens the menu");
    if (menu) {
        const Rect2Df box = menu->GetBounds();
        Check(menu->GetStyle().itemHeight >= 44, "its rows are high enough for a finger");
        Check(box.width >= 200 && box.width <= 360, "and it fits the window");
        b.Shot("menu");
        int slideshow = -1;
        for (size_t i = 0; i < menu->GetItems().size(); ++i)
            if (menu->GetItems()[i].label == "Start the slideshow") slideshow = static_cast<int>(i);
        Check(slideshow >= 0, "with the slide show in it");
        bool saveAs = false;
        for (const MenuItemData& item : menu->GetItems()) saveAs = saveAs || item.label == "Save as\xE2\x80\xA6";
        Check(saveAs, "and Save as");
        const auto fit = [&b] {
            UltraCanvasMenu* open = b.Menu();
            if (open)
                for (const MenuItemData& item : open->GetItems())
                    if (item.label == "Fit to screen") return true;
            return false;
        };
        Check(!fit(), "a picture that fits already is not offered to be fitted");
        menu->CloseMenu();
        b.Frame();
        viewer->ZoomIn();
        b.Tap(b.Middle("MV_More"));
        menu = b.Menu();
        Check(menu && fit(), "an enlarged one is");
        for (const MenuItemData& item : menu ? menu->GetItems() : std::vector<MenuItemData>())
            if (item.label == "Fit to screen") {
                const auto chosen = item.onClick;
                chosen();
                break;
            }
        Check(b.Surface().IsAutoFit(), "and choosing it fits the picture");
        if (slideshow >= 0) menu->GetItems()[slideshow].onClick();
        menu->CloseMenu();
        b.Frame();
    }
    Check(viewer->IsSlideshowPlaying() && !b.Bars(), "which runs without the bars");
    const int before = index();
    b.Tap(b.Middle("MV_Surface"));
    Check(!viewer->IsSlideshowPlaying() && b.Bars() && index() == before, "and a tap pauses it and brings them back");

    std::cout << "\nFull screen, and the desktop's layout\n";
    viewer->SetFullScreen(true);
    b.Frame();
    Check(!b.Shown("MV_PhoneHeader") && !b.Shown("MV_Toolbar"), "full screen puts the header aside");
    viewer->SetFullScreen(false);
    b.Frame();
    Check(b.Bars() && !b.Shown("MV_Toolbar"), "and brings it back, not the toolbar");
    viewer->SetPhoneLayout(false);
    b.Frame();
    Check(b.Shown("MV_Toolbar") && !b.Shown("MV_PhoneHeader") && b.Box("MV_Bottom").height == 26 &&
          b.Box("MV_Details").height == 20, "switched off, the toolbar and the small bar are back");
    viewer->SetPhoneLayout(true);
    b.Frame();

    std::cout << "\nBack\n";
    b.Send(UCEventType::MouseDown, b.Middle("MV_Back"));
    b.Send(UCEventType::MouseUp, b.Middle("MV_Back"));
    Check(viewerWindow.IsOpen(), "does not close the window in the middle of its own click");
    b.Pump(50);
    Check(!viewerWindow.IsOpen() && b.window->GetState() == WindowState::Closed, "but right after it");
    Check(viewer->GetCount() == 0, "and the file is let go of");
    Check(host->GetState() != WindowState::Closed, "the window it came from is still there");
    options.phoneLayout = false;
    Check(viewerWindow.Show(files[0], host.get(), options) && viewerWindow.IsOpen() &&
          !viewerWindow.GetViewer()->IsPhoneLayout(), "another file opens again, in the desktop's layout unless asked");
    viewerWindow.Close();
    Check(!viewerWindow.IsOpen(), "(closed)");

    std::error_code ignored;
    fs::remove_all(folder, ignored);
    std::cout << "\n" << (g_checks - g_failures) << " of " << g_checks << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}

// Tests/SaveSettingsPreviewTest.cpp
// The save settings dialog's preview and its greyed-out settings.
//
// Quality is greyed out while Lossless is ticked, and is then truly without
// effect on the picture: an AVIF written lossless is the same at any quality.
//
// The preview (UltraCanvasExportPreview) shows the pixels the export writes:
// compared with a file written with the same settings. It opens on the part
// with something to see, the frame on its map chooses another, by pointer and
// by keyboard, the list under the map enlarges it 1 to 5 times, and a drawing is drawn again at the size chosen. A dialog
// closed while a preview is being made ends cleanly.
//
// The step a Save dialog without a Settings button takes after it (the
// platform's, the browser's: UltraCanvasFileLoader::AskSaveSettings) asks for
// a bitmap type of a picture with a size and for nothing else, hands on the
// size chosen, and turns Cancel into Cancel.
//
// Opens real windows, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY. ULTRACANVAS_SCREENSHOT_DIR keeps pictures of the dialog.
// Version: 1.1.0 - the settings asked for after the platform's save dialog
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasExportPreview.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRasterDocument.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasWindow.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

using namespace UltraCanvas;
namespace fs = std::filesystem;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        ++testCount;                                                          \
        if (condition) { std::cout << "PASS: " << name << std::endl; }        \
        else { ++failCount; std::cerr << "FAIL: " << name << std::endl; }     \
    } while (0)

#define SKIP_ALL(why)                                                         \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << why << std::endl; \
            return 1;                                                         \
        }                                                                     \
        std::cout << "SKIP: " << why << std::endl;                            \
        return failCount ? 1 : 0;                                             \
    } while (0)

namespace {

class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
    using UltraCanvasApplicationBase::ProcessTimers;
};

void SetVariable(const char* name, const std::string& value) {
#ifdef _WIN32
    _putenv_s(name, value.c_str());
#else
    setenv(name, value.c_str(), 1);
#endif
}

bool PumpUntil(TestApplication& app, const std::shared_ptr<UltraCanvasModalDialog>& dialog,
               const std::function<bool()>& done, int seconds = 20) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    while (std::chrono::steady_clock::now() < deadline) {
        app.ProcessEvents();
        app.ProcessTimers();
        app.ProcessPostedTasks();
        if (dialog) dialog->UpdateAndRender();
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return done();
}

// Plain blue-grey with a see-through corner at the top left, and all its
// detail in a patch at the bottom right.
FileSavePixels Picture(int w, int h) {
    FileSavePixels p;
    p.width = w;
    p.height = h;
    p.rgba.resize(static_cast<size_t>(w) * h * 4);
    unsigned seed = 7;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            uint8_t* px = &p.rgba[(static_cast<size_t>(y) * w + x) * 4];
            const bool detail = x > w * 3 / 4 && y > h * 3 / 4;
            seed = seed * 1103515245u + 12345u;
            const int noise = detail ? static_cast<int>((seed >> 16) % 160) : 0;
            px[0] = static_cast<uint8_t>(60 + noise);
            px[1] = static_cast<uint8_t>(90 + (detail && (x / 3) % 2 ? 100 : 0));
            px[2] = static_cast<uint8_t>(140 - noise / 2);
            px[3] = x < w / 8 && y < h / 8 ? 0 : 255;
        }
    return p;
}

FileSavePicture Bitmap(int w, int h) {
    FileSavePicture picture;
    picture.width = w;
    picture.height = h;
    picture.pixels = [w, h](int, int, FileSavePixels& out) { out = Picture(w, h); return true; };
    return picture;
}

struct Opened {
    std::shared_ptr<UltraCanvasModalDialog> dialog;
    UltraCanvasExportPreview* preview = nullptr;
    template <class T> T* Find(const std::string& id) const {
        return dialog ? dynamic_cast<T*>(dialog->FindChildById(id)) : nullptr;
    }
};

Opened Open(const std::string& type, const FileSavePicture& picture, float fontSize = 0.0f) {
    Opened o;
    const size_t before = UltraCanvasDialogManager::GetActiveDialogs().size();
    UltraCanvasFileLoader::ShowSaveSettingsDialog(type, picture, FileSaveImageSize(), nullptr, nullptr, fontSize);
    const auto now = UltraCanvasDialogManager::GetActiveDialogs();
    if (now.size() > before) o.dialog = now.back();
    if (o.dialog) for (int i = 0; i < 3; ++i) o.dialog->UpdateAndRender();
    o.preview = o.Find<UltraCanvasExportPreview>("SaveSettingsPreviewPicture");
    return o;
}

void Mouse(TestApplication& app, const std::shared_ptr<UltraCanvasModalDialog>& dialog, UCEventType type,
           const Point2Dd& at) {
    UCEvent e;
    e.type = type;
    e.button = UCMouseButton::Left;
    e.targetWindow = dialog;
    e.nativeWindowHandle = dialog->GetNativeHandle();
    e.pointerWindow = Point2Di(static_cast<int>(std::lround(at.x)), static_cast<int>(std::lround(at.y)));
    e.pointer = e.pointerWindow;
    app.DispatchEvent(e);
}

void Click(TestApplication& app, const Opened& o, UltraCanvasUIElement* element) {
    const Rect2Df b = element->GetBoundsInWindow();
    const Point2Dd at(b.x + 8, b.y + b.height / 2);
    Mouse(app, o.dialog, UCEventType::MouseDown, at);
    Mouse(app, o.dialog, UCEventType::MouseUp, at);
}

void Key(TestApplication& app, const Opened& o, UCKeys key) {
    UCEvent e;
    e.type = UCEventType::KeyDown;
    e.virtualKey = key;
    e.targetWindow = o.dialog;
    e.nativeWindowHandle = o.dialog->GetNativeHandle();
    app.DispatchEvent(e);
}

void Screenshot(const Opened& o, const std::string& name) {
    const char* dir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR");
    if (!dir || !o.dialog) return;
    o.dialog->UpdateAndRender();
    const int w = static_cast<int>(o.dialog->GetWidth()), h = static_cast<int>(o.dialog->GetHeight());
    std::ofstream out(std::string(dir) + "/" + name + ".ppm", std::ios::binary);
    out << "P6\n" << w << " " << h << "\n255\n";
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            Color px;
            if (!o.dialog->GetPixelColor(x, y, px)) px = Colors::Black;
            out.put(static_cast<char>(px.r)).put(static_cast<char>(px.g)).put(static_cast<char>(px.b));
        }
}

// The largest difference in any channel; 999 when the sizes differ.
int MostDifferent(const UCPixmap& a, const UCPixmap& b) {
    if (a.GetWidth() != b.GetWidth() || a.GetHeight() != b.GetHeight()) return 999;
    int most = 0;
    for (int y = 0; y < a.GetHeight(); ++y)
        for (int x = 0; x < a.GetWidth(); ++x) {
            const uint32_t p = a.GetPixel(x, y), q = b.GetPixel(x, y);
            for (int shift = 0; shift < 32; shift += 8)
                most = std::max(most, std::abs(static_cast<int>((p >> shift) & 255) - static_cast<int>((q >> shift) & 255)));
        }
    return most;
}

std::shared_ptr<UCPixmap> WriteAndRead(const FileSavePixels& p, const std::string& path,
                                       const UCImageSave::ImageExportOptions& options, uint64_t& bytes) {
    auto image = UCImage::FromRgba(p.rgba.data(), p.width, p.height);
    const std::string error = image ? image->Save(path, options) : "no picture";
    if (!error.empty()) { std::cerr << "      " << error << std::endl; return nullptr; }
    bytes = static_cast<uint64_t>(fs::file_size(PathFromUtf8(path)));
    auto read = UCImage::Load(path);
    return read ? read->CreatePixmap(read->GetWidth(), read->GetHeight(), ImageFitMode::Fill) : nullptr;
}

} // namespace

int main() {
    // The settings of whoever runs this stay theirs.
    const fs::path scratch = fs::temp_directory_path() / "ultracanvas-save-settings-preview-test";
    std::error_code ec;
    fs::remove_all(scratch, ec);
    fs::create_directories(scratch);
    for (const char* name : {"HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "APPDATA", "LOCALAPPDATA"})
        SetVariable(name, PathToUtf8(scratch));

    // ===== WHAT IS UNUSED =====
    {
        FileSaveFormat webp;
        UltraCanvasFileLoader::FindSaveFormat("webp", webp);
        FileSaveSettings s = UltraCanvasFileLoader::GetSaveSettings("webp");
        const auto* quality = webp.FindSetting("quality");
        const auto* alpha = webp.FindSetting("alphaQuality");
        const auto* effort = webp.FindSetting("effort");
        TEST("WebP's settings are all used to begin with",
             quality && alpha && effort && !quality->IsUnused(s) && !alpha->IsUnused(s) && !effort->IsUnused(s));
        s.SetBool("lossless", true);
        TEST("Lossless leaves both qualities unused, not the effort",
             quality && alpha && effort && quality->IsUnused(s) && alpha->IsUnused(s) && !effort->IsUnused(s));
        s.SetBool("lossless", false);
        s.SetBool("transparency", false);
        TEST("Without transparency its quality alone is unused",
             quality && alpha && !quality->IsUnused(s) && alpha->IsUnused(s));
        std::string missing;
        for (const FileSaveFormat& f : UltraCanvasFileLoader::GetSaveFormats()) {
            const auto* q = f.FindSetting("quality");
            if (!q || !f.FindSetting("lossless")) continue;
            FileSaveSettings on = UltraCanvasFileLoader::GetSaveSettings(f.Key());
            on.SetBool("lossless", true);
            if (!q->IsUnused(on)) missing += " " + f.name;
        }
        TEST("So for every format with both settings", missing.empty());
    }

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");
    TestApplication app;
    if (!app.Initialize("SaveSettingsPreviewTest")) SKIP_ALL("application would not initialise");

#ifdef HAS_LIBVIPS
    // ===== LOSSLESS IS LOSSLESS =====
    if (VipsCanEncode(".avif") && VipsCanDecode(".avif")) {
        const FileSavePixels p = Picture(200, 160);
        FileSaveSettings s = UltraCanvasFileLoader::GetSaveSettings("avif");
        s.SetBool("lossless", true);
        s.SetInt("speed", 9);
        uint64_t lowBytes = 0, highBytes = 0;
        UCImageSave::ImageExportOptions options;
        s.SetInt("quality", 5);
        UltraCanvasFileLoader::GetImageExportOptions("avif", s, options);
        auto low = WriteAndRead(p, PathToUtf8(scratch / "low.avif"), options, lowBytes);
        s.SetInt("quality", 95);
        UltraCanvasFileLoader::GetImageExportOptions("avif", s, options);
        auto high = WriteAndRead(p, PathToUtf8(scratch / "high.avif"), options, highBytes);
        TEST("A lossless AVIF is the same at any quality", low && high && lowBytes == highBytes && MostDifferent(*low, *high) == 0);
        auto original = UCImage::FromRgba(p.rgba.data(), p.width, p.height);
        auto as = original->CreatePixmap(p.width, p.height, ImageFitMode::Fill);
        const int off = low && as ? MostDifferent(*low, *as) : 999;
        std::cerr << "      lossless AVIF, quality 5: most a channel is off " << off << std::endl;
        TEST("... and the picture to within the rounding of its colour model", off <= 2);
    }

    // ===== NO TRANSPARENCY IN THE FORMAT =====
    // The picture's see-through corner is white in such a file, and in its
    // preview, whichever way it is written.
    {
        std::string dark;
        for (const char* ext : {"jpg", "ppm", "hdr", "bmp"}) {
            if (!UltraCanvasFileLoader::CanSaveImage(ext)) continue;
            UCImageSave::ImageExportOptions options;
            uint64_t bytes = 0;
            const std::string path = PathToUtf8(scratch / (std::string("corner.") + ext));
            if (!UltraCanvasFileLoader::GetImageExportOptions(path, options)) { dark += std::string(" ") + ext; continue; }
            auto read = WriteAndRead(Picture(160, 160), path, options, bytes);
            const uint32_t corner = read ? read->GetPixel(4, 4) : 0;
            const bool white = ((corner >> 16) & 255) >= 250 && ((corner >> 8) & 255) >= 250 && (corner & 255) >= 250;
            if (!white) dark += std::string(" ") + ext;
        }
        TEST("A format without transparency shows white where the picture is see-through" +
             (dark.empty() ? "" : " - not:" + dark), dark.empty());
    }

    // ===== GREYED OUT =====
    {
        Opened o = Open("webp", FileSavePicture());
        TEST("Settings without a picture have no preview", o.dialog && !o.preview);
        auto* lossless = o.Find<UltraCanvasCheckbox>("SaveSetting_lossless");
        auto* quality = o.Find<UltraCanvasSlider>("SaveSetting_quality");
        auto* number = o.Find<UltraCanvasLabel>("SaveSetting_quality-value");
        auto* caption = o.Find<UltraCanvasLabel>("SaveSetting_quality-caption");
        auto* alpha = o.Find<UltraCanvasSlider>("SaveSetting_alphaQuality");
        auto* effort = o.Find<UltraCanvasSlider>("SaveSetting_effort");
        auto* keep = o.Find<UltraCanvasCheckbox>("SaveSetting_transparency");
        auto* defaults = o.Find<UltraCanvasButton>("SaveSettingsDefaults");
        if (lossless && quality && number && caption && alpha && effort && keep && defaults) {
            TEST("Quality can be set", !quality->IsDisabled() && !alpha->IsDisabled());
            Click(app, o, lossless);
            TEST("Lossless ticked: Quality is greyed out, its caption and number too",
                 lossless->IsChecked() && quality->IsDisabled() && number->IsDisabled() && caption->IsDisabled());
            TEST("... and Transparency quality, but not Effort", alpha->IsDisabled() && !effort->IsDisabled());
            Screenshot(o, "greyed");
            Click(app, o, lossless);
            TEST("Unticked: both are back", !quality->IsDisabled() && !caption->IsDisabled() && !alpha->IsDisabled());
            Click(app, o, keep);
            TEST("Without transparency its quality is greyed out", alpha->IsDisabled() && !quality->IsDisabled());
            Click(app, o, lossless);
            defaults->onClick();
            TEST("Defaults brings them back", !alpha->IsDisabled() && !quality->IsDisabled());
        } else {
            TEST("The WebP settings are all there", false);
        }
        if (o.dialog) o.dialog->CloseDialog(DialogResult::Cancel);
    }

    // ===== THE PREVIEW =====
    {
        constexpr int kW = 1600, kH = 1200;
        Opened o = Open("jpg", Bitmap(kW, kH));
        TEST("A picture's settings have a preview", o.preview != nullptr);
        if (o.preview) {
            UltraCanvasExportPreview* preview = o.preview;
            const Rect2Df at = preview->GetBoundsInWindow();
            TEST("... inside the dialog", at.Right() <= o.dialog->GetWidth() && at.Bottom() <= o.dialog->GetHeight());
            TEST("It is made", PumpUntil(app, o.dialog, [&]() {
                return preview->GetState() == ExportPreviewState::Ready; }));
            Rect2Dd area = preview->GetVisibleArea();
            TEST("It opens on the part with the detail", area.x > kW / 2 && area.y > kH / 2);
            TEST("... at twice the size: half the view's pixels", std::abs(area.width * 2 - preview->GetZoomBounds().width) < 0.01);

            const Rect2Dd square = preview->GetZoomBounds(), beside = preview->GetMapBounds();
            TEST("... a square cut out of the picture",
                 square.width == square.height && area.width == area.height && square.height == preview->GetHeight());
            TEST("... with the map left of it", beside.x >= 0 && beside.x + beside.width < square.x);
            auto* zoom = o.Find<UltraCanvasDropdown>("SaveSettingsPreviewPicture-zoom");
            const Rect2Df list = zoom ? zoom->GetBoundsInWindow() : Rect2Df();
            TEST("... and the zoom list under the map, left of the square too",
                 zoom && list.y >= at.y + beside.y + beside.height && list.Bottom() <= at.Bottom() &&
                 list.x >= at.x && list.Right() < at.x + square.x && list.width >= 40);

            auto* quality = o.Find<UltraCanvasSlider>("SaveSetting_quality");
            const uint64_t before = preview->GetFileSize();
            // Moved on while the first change is being made: that one's
            // result must not pass for this one's.
            if (quality) quality->SetValue(95);
            int early = 0;
            PumpUntil(app, o.dialog, [&]() { return ++early > 45; });
            if (quality) quality->SetValue(8);
            TEST("A change of quality makes a new one", PumpUntil(app, o.dialog, [&]() {
                return preview->GetState() == ExportPreviewState::Ready; }) && preview->GetFileSize() > 0 &&
                preview->GetFileSize() < before);

            // The file itself, written with what the dialog would store.
            FileSaveSettings s = UltraCanvasFileLoader::GetSaveSettings("jpg");
            s.SetInt("quality", 8);
            UCImageSave::ImageExportOptions options;
            UltraCanvasFileLoader::GetImageExportOptions("jpg", s, options);
            uint64_t bytes = 0;
            auto file = WriteAndRead(Picture(kW, kH), PathToUtf8(scratch / "export.jpg"), options, bytes);
            Rect2Di whole;
            auto shown = preview->GetExportedPixels(&whole);
            TEST("It shows the very pixels the export writes",
                 file && shown && whole.width == kW && whole.height == kH && MostDifferent(*file, *shown) == 0);
            TEST("... and the file's size", bytes == preview->GetFileSize());
            auto* status = o.Find<UltraCanvasLabel>("SaveSettingsPreviewStatus");
            TEST("... which it says", status && !status->GetText().empty());

            // What is on the screen: a pixel of the export is a 2 x 2 square.
            area = preview->GetVisibleArea();
            o.dialog->UpdateAndRender();
            int wrong = 0;
            for (int i = 10; i < 60; i += 7) {
                const uint32_t want = shown ? shown->GetPixel(static_cast<int>(area.x) + i, static_cast<int>(area.y) + i) : 0;
                for (int d = 0; d < 2; ++d) {
                    Color got;
                    o.dialog->GetPixelColor(static_cast<int>(at.x + square.x) + 2 * i + d, static_cast<int>(at.y) + 2 * i + d, got);
                    if (got.r != ((want >> 16) & 255) || got.g != ((want >> 8) & 255) || got.b != (want & 255)) ++wrong;
                }
            }
            TEST("Enlarged to sharp squares", wrong == 0);
            Screenshot(o, "preview-jpg");

            // The zoom list: 1 to 5, about the same middle.
            auto middle = [&]() {
                const Rect2Dd a = preview->GetVisibleArea();
                return Point2Dd(a.x + a.width / 2, a.y + a.height / 2);
            };
            TEST("The list offers 1 to 5 and stands at 2", zoom && zoom->GetItemCount() == 5 && zoom->GetSelectedIndex() == 1);
            const Point2Dd at2 = middle();
            if (zoom) zoom->SetSelectedIndex(4);
            TEST("5 shows a fifth of the square's pixels, about the same middle",
                 preview->GetZoom() == 5 && std::abs(preview->GetVisibleArea().width * 5 - square.width) < 0.01 &&
                 std::abs(middle().x - at2.x) <= 1 && std::abs(middle().y - at2.y) <= 1);
            o.dialog->UpdateAndRender();
            area = preview->GetVisibleArea();
            wrong = 0;
            for (int i = 3; i < 40; i += 7) {
                const uint32_t want = shown ? shown->GetPixel(static_cast<int>(area.x) + i, static_cast<int>(area.y) + i) : 0;
                for (int d = 0; d < 5; ++d) {
                    Color got;
                    o.dialog->GetPixelColor(static_cast<int>(at.x + square.x) + 5 * i + d,
                                            static_cast<int>(at.y) + 5 * i + d, got);
                    if (got.r != ((want >> 16) & 255) || got.g != ((want >> 8) & 255) || got.b != (want & 255)) ++wrong;
                }
            }
            TEST("... in sharp squares of 5", wrong == 0);
            Screenshot(o, "preview-jpg-5");
            if (zoom) zoom->SetSelectedIndex(0);
            TEST("1 shows the square's own pixels", preview->GetVisibleArea().width == square.width);
            Screenshot(o, "preview-jpg-1");
            preview->SetZoom(2);
            TEST("Set by the program, the list follows; the middle is the first one's again",
                 zoom && zoom->GetSelectedIndex() == 1 && std::abs(middle().x - at2.x) <= 1 && std::abs(middle().y - at2.y) <= 1);

            // The map: pressed at a quarter in, then dragged to the middle.
            const Rect2Dd map = preview->GetMapBounds();
            auto onMap = [&](double fx, double fy) {
                return Point2Dd(at.x + map.x + map.width * fx, at.y + map.y + map.height * fy);
            };
            int told = 0;
            preview->onVisibleAreaChanged = [&told](const Rect2Dd&) { ++told; };
            auto centre = [&]() {
                const Rect2Dd a = preview->GetVisibleArea();
                return Point2Dd((a.x + a.width / 2) / kW, (a.y + a.height / 2) / kH);
            };
            Mouse(app, o.dialog, UCEventType::MouseDown, onMap(0.25, 0.25));
            TEST("A press on the map takes the frame there",
                 std::abs(centre().x - 0.25) < 0.02 && std::abs(centre().y - 0.25) < 0.02);
            Mouse(app, o.dialog, UCEventType::MouseMove, onMap(0.5, 0.5));
            TEST("... a drag moves it", std::abs(centre().x - 0.5) < 0.02 && std::abs(centre().y - 0.5) < 0.02);
            Mouse(app, o.dialog, UCEventType::MouseMove, onMap(3, 3));
            area = preview->GetVisibleArea();
            TEST("... and no further than the picture", area.x + area.width <= kW && area.y + area.height <= kH &&
                 area.x + area.width > kW - 2);
            Mouse(app, o.dialog, UCEventType::MouseUp, onMap(3, 3));
            TEST("... telling of each step", told == 3);

            // The enlarged part goes with the pointer.
            const Rect2Dd before2 = preview->GetVisibleArea();
            Mouse(app, o.dialog, UCEventType::MouseDown, Point2Dd(at.x + square.x + 50, at.y + 50));
            Mouse(app, o.dialog, UCEventType::MouseMove, Point2Dd(at.x + square.x + 90, at.y + 70));
            Mouse(app, o.dialog, UCEventType::MouseUp, Point2Dd(at.x + square.x + 90, at.y + 70));
            const Rect2Dd after2 = preview->GetVisibleArea();
            TEST("Dragging the enlarged part moves it half as far",
                 before2.x - after2.x == 20 && before2.y - after2.y == 10);
            TEST("... and gives it the keyboard", preview->IsFocused());
            Key(app, o, UCKeys::Left);
            TEST("The arrow keys move it too", preview->GetVisibleArea().x < after2.x);
        }
        if (o.dialog) o.dialog->CloseDialog(DialogResult::Cancel);
    }

    // ===== A WORD ON AN EMPTY PAGE =====
    {
        FileSavePicture page;
        page.width = 800;
        page.height = 1100;
        page.pixels = [](int, int, FileSavePixels& out) {
            out.width = 800;
            out.height = 1100;
            out.rgba.assign(800u * 1100u * 4u, 255);
            for (int y = 200; y < 220; ++y)
                for (int x = 100; x < 180; ++x)
                    if ((x / 6 + y / 6) % 2) for (int c = 0; c < 3; ++c) out.rgba[(static_cast<size_t>(y) * 800 + x) * 4 + c] = 0;
            return true;
        };
        Opened o = Open("png", page);
        const bool done = o.preview && PumpUntil(app, o.dialog, [&]() {
            return o.preview->GetState() == ExportPreviewState::Ready; });
        const Rect2Dd seen = o.preview ? o.preview->GetVisibleArea() : Rect2Dd();
        TEST("A word on an empty page is found, and shown in the middle",
             done && std::abs(seen.x + seen.width / 2 - 140) < 15 && std::abs(seen.y + seen.height / 2 - 210) < 15);
        if (o.dialog) o.dialog->CloseDialog(DialogResult::Cancel);
    }

    // ===== TRANSPARENCY AND LOSSLESS =====
    {
        const FileSavePixels p = Picture(300, 200);
        Opened o = Open("webp", Bitmap(300, 200), 9.0f);
        auto* lossless = o.Find<UltraCanvasCheckbox>("SaveSetting_lossless");
        auto* keep = o.Find<UltraCanvasCheckbox>("SaveSetting_transparency");
        if (o.preview && lossless && keep) {
            auto ready = [&]() { return PumpUntil(app, o.dialog, [&]() {
                return o.preview->GetState() == ExportPreviewState::Ready; }); };
            Click(app, o, lossless);
            ready();
            auto shown = o.preview->GetExportedPixels();
            auto original = UCImage::FromRgba(p.rgba.data(), p.width, p.height)->CreatePixmap(300, 200, ImageFitMode::Fill);
            TEST("Lossless shows the picture itself", shown && original && MostDifferent(*shown, *original) == 0);
            TEST("... its corner see-through", shown && (shown->GetPixel(2, 2) >> 24) == 0);
            Screenshot(o, "preview-webp-9");
            Click(app, o, keep);
            ready();
            shown = o.preview->GetExportedPixels();
            TEST("Without transparency the corner is white", shown && shown->GetPixel(2, 2) == 0xFFFFFFFFu);
        } else {
            TEST("WebP has a preview", false);
        }
        if (o.dialog) o.dialog->CloseDialog(DialogResult::Cancel);
    }

    // ===== ANOTHER SIZE =====
    {
        FileSavePicture drawing;
        drawing.width = 200;
        drawing.height = 100;
        drawing.drawing = true;
        std::vector<Size2Di> asked;
        drawing.pixels = [&asked](int w, int h, FileSavePixels& out) {
            asked.push_back(Size2Di(w, h));
            out = Picture(w, h);
            return true;
        };
        Opened o = Open("png", drawing);
        auto* width = o.Find<UltraCanvasSpinner>("SaveSizeWidth");
        if (o.preview && width) {
            auto ready = [&]() { return PumpUntil(app, o.dialog, [&]() {
                return o.preview->GetState() == ExportPreviewState::Ready; }); };
            ready();
            width->SetValue(600);
            ready();
            Rect2Di whole;
            o.preview->GetExportedPixels(&whole);
            TEST("A drawing is drawn again at the size chosen",
                 asked.size() == 2 && asked.back().width == 600 && asked.back().height == 300);
            TEST("... and shown at it", whole.width == 600 && whole.height == 300);
            const Rect2Dd seen = o.preview->GetVisibleArea();
            TEST("... where there is something to see, now that it no longer fits",
                 seen.x + seen.width > 450 && seen.y + seen.height > 225);
            Screenshot(o, "preview-png-600");
        } else {
            TEST("PNG has a preview", false);
        }
        if (o.dialog) o.dialog->CloseDialog(DialogResult::Cancel);
    }

    // ===== AS A DOCUMENT IS SAVED =====
    // UltraPaint and ArtCreator write through UCRasterDocument: its file and
    // the preview agree on what is see-through and what is on white.
    {
        const FileSavePixels p = Picture(160, 120);
        std::string differs, wrong;
        const auto compare = [&](const std::string& ext, bool keep) {
            if (!UltraCanvasFileLoader::CanSaveImage(ext) || !UltraCanvasExportPreview::CanPreview(ext)) return;
            const std::string name = " " + ext + (keep ? "+" : "-");
            FileSaveSettings s = UltraCanvasFileLoader::GetSaveSettings(ext);
            FileSaveFormat format;
            const bool hasSetting = UltraCanvasFileLoader::FindSaveFormat(ext, format) && format.FindSetting("transparency");
            if (hasSetting) { s.SetBool("transparency", keep); UltraCanvasFileLoader::SetSaveSettings(s); }
            Opened o = Open(ext, Bitmap(160, 120));
            PumpUntil(app, o.dialog, [&]() { return !o.preview || o.preview->GetState() == ExportPreviewState::Ready; });
            auto shown = o.preview ? o.preview->GetExportedPixels() : nullptr;
            UCRasterDocument doc(160, 120, RasterPixel(0, 0, 0, 0));
            std::copy(p.rgba.begin(), p.rgba.end(), doc.GetActiveLayer()->Data());
            UCImageSave::ImageExportOptions options;
            std::string error;
            const std::string path = PathToUtf8(scratch / ("document." + ext));
            const bool saved = UltraCanvasFileLoader::GetImageExportOptions(path, options) &&
                               doc.SaveToFile(path, error, &options);
            auto file = saved ? UCImage::Load(path) : nullptr;
            auto written = file ? file->CreatePixmap(160, 120, ImageFitMode::Fill) : nullptr;
            const uint32_t expected = hasSetting && keep ? 0x00000000u : 0xFFFFFFFFu;
            if (!shown || !written || std::abs(static_cast<int>(shown->GetPixel(3, 3) >> 24) -
                                               static_cast<int>(written->GetPixel(3, 3) >> 24)) > 2 ||
                std::abs(static_cast<int>(shown->GetPixel(3, 3) & 255) -
                         static_cast<int>(written->GetPixel(3, 3) & 255)) > 5) differs += name;
            if (written && (written->GetPixel(3, 3) >> 24) != (expected >> 24)) wrong += name;
            if (o.dialog) o.dialog->CloseDialog(DialogResult::Cancel);
            UltraCanvasFileLoader::ResetSaveSettings(ext);
        };
        for (const char* ext : {"png", "bmp", "qoi", "tif"}) { compare(ext, true); compare(ext, false); }
        for (const char* ext : {"jpg", "ppm", "hdr"}) compare(ext, true);
        TEST("The preview is see-through where the document's file is" + (differs.empty() ? "" : " - not:" + differs),
             differs.empty());
        TEST("... which is where Keep transparency says so" + (wrong.empty() ? "" : " - not:" + wrong), wrong.empty());
    }

    // ===== EVERY TYPE THAT HAS ONE =====
    {
        std::string bad;
        for (const FileSaveFormat& f : UltraCanvasFileLoader::GetSaveFormats()) {
            if (!f.bitmap || !UltraCanvasExportPreview::CanPreview(f.Key())) continue;
            Opened o = Open(f.Key(), Bitmap(320, 240));
            const bool done = o.preview && PumpUntil(app, o.dialog, [&]() {
                return o.preview->GetState() == ExportPreviewState::Ready ||
                       o.preview->GetState() == ExportPreviewState::Failed; });
            const bool ok = done && o.preview->GetState() == ExportPreviewState::Ready && o.preview->GetExportedPixels();
            std::cerr << "      " << f.name << ": " << (ok ? std::to_string(o.preview->GetFileSize()) + " bytes"
                                                          : std::string("no preview")) << std::endl;
            if (!ok) bad += " " + f.name;
            if (o.dialog) o.dialog->CloseDialog(DialogResult::Cancel);
        }
        TEST("Every type said to have a preview has one", bad.empty());
        if (!bad.empty()) std::cerr << "      without:" << bad << std::endl;
    }

    // ===== AFTER THE PLATFORM'S SAVE DIALOG =====
    {
        struct Answer { int times = 0; DialogResult result = DialogResult::NoResult; FileSaveImageSize size; };
        const auto ask = [](const FileDialogOptions& opts, const std::string& path, std::shared_ptr<Answer>& answer) {
            answer = std::make_shared<Answer>();
            Opened o;
            const size_t before = UltraCanvasDialogManager::GetActiveDialogs().size();
            UltraCanvasFileLoader::AskSaveSettings(opts, path,
                [answer](DialogResult r, const FileSaveImageSize& size) {
                    ++answer->times;
                    answer->result = r;
                    answer->size = size;
                });
            const auto now = UltraCanvasDialogManager::GetActiveDialogs();
            if (now.size() > before) o.dialog = now.back();
            if (o.dialog) for (int i = 0; i < 3; ++i) o.dialog->UpdateAndRender();
            o.preview = o.Find<UltraCanvasExportPreview>("SaveSettingsPreviewPicture");
            return o;
        };
        FileDialogOptions picture;
        picture.SetImageSize(400, 300)
               .SetPicturePixels([](int, int, FileSavePixels& out) { out = Picture(400, 300); return true; });
        std::shared_ptr<Answer> answer;

        Opened o = ask(picture, "/somewhere/photo.JPEG", answer);
        TEST("A picture's settings are asked for once it has a name", o.dialog && answer->times == 0);
        TEST("... with the preview", o.preview != nullptr);
        if (auto* width = o.Find<UltraCanvasSpinner>("SaveSizeWidth")) width->SetValue(200);
        if (auto* quality = o.Find<UltraCanvasSlider>("SaveSetting_quality")) quality->SetValue(33);
        if (o.dialog) o.dialog->ActivateButton(DialogButton::OK);
        TEST("OK hands on the size chosen", answer->times == 1 && answer->result == DialogResult::OK &&
                                            answer->size.width == 200 && answer->size.height == 150);
        UCImageSave::ImageExportOptions options;
        TEST("... and the file is written with the settings", UltraCanvasFileLoader::GetImageExportOptions(
                 "/somewhere/photo.JPEG", answer->size, options) && options.jpeg.quality == 33 &&
                 options.targetWidth == 200 && options.targetHeight == 150);

        o = ask(picture, "photo.jpg", answer);
        if (o.dialog) o.dialog->ActivateButton(DialogButton::OK);
        TEST("The picture's own size is no size chosen",
             answer->times == 1 && answer->result == DialogResult::OK && answer->size.IsOriginal());

        o = ask(picture, "photo.jpg", answer);
        if (auto* width = o.Find<UltraCanvasSpinner>("SaveSizeWidth")) width->SetValue(200);
        if (auto* quality = o.Find<UltraCanvasSlider>("SaveSetting_quality")) quality->SetValue(77);
        if (o.dialog) o.dialog->ActivateButton(DialogButton::Cancel);
        TEST("Cancel cancels the save", answer->times == 1 && answer->result == DialogResult::Cancel &&
                                        answer->size.IsOriginal());
        TEST("... and keeps the settings", UltraCanvasFileLoader::GetSaveSettings("jpg").GetInt("quality") == 33);
        o = ask(picture, "photo.jpg", answer);
        if (o.dialog) o.dialog->CloseDialog(DialogResult::Close);
        TEST("So does closing the window", answer->times == 1 && answer->result == DialogResult::Cancel);

        o = ask(picture, "photo.bmp", answer);
        TEST("A type with nothing but its size is asked for that",
             o.dialog && o.Find<UltraCanvasSpinner>("SaveSizeWidth"));
        if (o.dialog) o.dialog->CloseDialog(DialogResult::Cancel);

        const auto unasked = [&](const FileDialogOptions& opts, const std::string& path) {
            Opened shown = ask(opts, path, answer);
            const bool ok = !shown.dialog && answer->times == 1 && answer->result == DialogResult::OK &&
                            answer->size.IsOriginal();
            if (shown.dialog) shown.dialog->CloseDialog(DialogResult::Cancel);
            return ok;
        };
        TEST("A drawing type is not asked for", unasked(picture, "page.svg"));
        TEST("... nor a layered picture", unasked(picture, "work.ucd"));
        TEST("... nor a type that is no picture", unasked(picture, "notes.txt") && unasked(picture, "noextension"));
        TEST("... nor a picture whose size is not given", unasked(FileDialogOptions(), "photo.jpg"));
        TEST("... nor when the program's writer reads no settings",
             unasked(FileDialogOptions(picture).SetSaveSettingsButton(false), "photo.jpg"));
        UltraCanvasFileLoader::ResetSaveSettings("jpg");
    }

    // ===== CLOSED WHILE IT WORKS =====
    {
        Opened o = Open("webp", Bitmap(2000, 1500));
        if (auto* effort = o.Find<UltraCanvasSlider>("SaveSetting_effort")) effort->SetValue(6);
        // A type that takes a good while for the whole picture.
        Rect2Di first;
        PumpUntil(app, o.dialog, [&]() { return !o.preview || o.preview->GetExportedPixels(&first) != nullptr; });
        TEST("The part shown is there before the whole file", first.width > 0 && first.width < 2000 && first.height < 1500);
        if (o.dialog) o.dialog->CloseDialog(DialogResult::Cancel);
        o = Opened();
        UltraCanvasExportPreview::FinishBackgroundWork();
        app.ProcessPostedTasks();
        TEST("A dialog closed while its preview is made ends cleanly", true);
        int left = 0;
        for (const auto& entry : fs::directory_iterator(fs::temp_directory_path(), ec))
            if (PathToUtf8(entry.path().filename()).rfind("ultracanvas-preview-", 0) == 0) ++left;
        TEST("No temporary file is left behind", left == 0);
    }
#endif

    fs::remove_all(scratch, ec);
    std::cout << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount ? 1 : 0;
}

// Tests/PartialRepaintTest.cpp
// What an element asks to have drawn again covers everything it draws.
//
// A frame draws only its dirty rectangles. An element the layout placed at a
// fraction of a pixel (a stretched column, a centred row) is drawn at whole
// pixels, each container it sits in dropping its own fraction, while the
// rectangle it asked for added the fractions up and dropped them once: it
// began to the right of the drawn left edge, or ended short of the right one.
// A field that got the keyboard kept one or two sides of its border grey.
//
// The check is the same everywhere: after a change the frame that draws only
// what is dirty leaves the same screen as a frame that draws everything.
//
// Runs headless: a window stand-in whose screen is an offscreen surface, so
// UpdateAndRender() lays out, paints and composites exactly as a real window
// does.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasContainer.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasWindow.h"

#include <cairo/cairo.h>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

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

namespace {

class ScreenWindow : public UltraCanvasWindowBase {
public:
    static constexpr int kWidth = 160;
    static constexpr int kHeight = 120;
    cairo_surface_t* screen = nullptr;

    ScreenWindow() {
        config_.width = kWidth;
        config_.height = kHeight;
        SetBounds(Rect2Df(0, 0, kWidth, kHeight));
        screen = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, kWidth, kHeight);
        nativeSurface = screen;
        renderContext = CreateRenderContext(Size2Di(kWidth, kHeight), nativeSurface);
        _created = renderContext != nullptr;
        _windowVisible = true;
        DrawEverythingAgain();
    }
    ~ScreenWindow() override {
        CloseAllPopups();
        renderContext.reset();
        cairo_surface_destroy(screen);
    }

    bool Ready() const { return _created; }
    void Frame() { UpdateAndRender(); }
    // Everything drawn again where it is: no new layout, which would put a
    // field back that the test moved.
    void DrawEverythingAgain(UltraCanvasUIElement* popup = nullptr) {
        AddDirtyRectangle(Rect2Di(0, 0, kWidth, kHeight));
        if (popup) AddPopupDirtyRect(popup, Rect2Di(0, 0, kWidth, kHeight));
    }

    // The whole screen, a value per pixel.
    std::vector<uint32_t> Pixels() const {
        cairo_surface_flush(screen);
        const unsigned char* data = cairo_image_surface_get_data(screen);
        const int stride = cairo_image_surface_get_stride(screen);
        std::vector<uint32_t> pixels;
        pixels.reserve(kWidth * kHeight);
        for (int y = 0; y < kHeight; ++y) {
            const auto* row = reinterpret_cast<const uint32_t*>(data + y * stride);
            for (int x = 0; x < kWidth; ++x) pixels.push_back(row[x] & 0xFFFFFF);
        }
        return pixels;
    }

    void SetFocusedElement(UltraCanvasUIElement*) override {}
    void Show() override {}
    void Hide() override {}
    void RaiseAndFocus() override {}
    void SetWindowTitle(const std::string&) override {}
    void SetWindowIcon(const std::string&) override {}
    void SetWindowPosition(int, int) override {}
    void SetWindowSize(int, int) override {}
    void Minimize() override {}
    void Maximize() override {}
    void Restore() override {}
    void SetFullscreen(bool) override {}
    void SetResizable(bool) override {}
    void GetScreenSize(int& width, int& height) const override { width = kWidth; height = kHeight; }
    NativeWindowHandle GetNativeHandle() const override { return NativeWindowHandle{}; }
    void InvalidateWindowNative() override {}

protected:
    bool CreateNative() override { return true; }
    void DestroyNative() override {}
    void DoResizeNative() override {}
    bool RecreateNativeSurface() override { return true; }
};

// A box with a border, as a field is: focused, the border is another colour.
class Field : public UltraCanvasUIElement {
public:
    bool focused = false;
    int64_t pixelsAsked = 0;

    Field(float x, float y, float w, float h) : UltraCanvasUIElement("field", x, y, w, h) {}

    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override {
        pixelsAsked = static_cast<int64_t>(dirtyRect.width) * static_cast<int64_t>(dirtyRect.height);
        ctx->DrawFilledRectangle(GetLocalBounds(), Color(255, 255, 255, 255), 1.0,
                                 focused ? Color(0, 120, 215, 255) : Color(128, 128, 128, 255));
    }
};

std::shared_ptr<UltraCanvasContainer> Box(float x, float y, float w, float h) {
    auto box = std::make_shared<UltraCanvasContainer>("box", x, y, w, h);
    box->SetBackgroundColor(Color(240, 240, 240, 255));
    return box;
}

// How many pixels the frame of the change left different from the same window
// drawn whole.
int LeftBehind(ScreenWindow& win, UltraCanvasUIElement* popup = nullptr) {
    win.Frame();
    const std::vector<uint32_t> partial = win.Pixels();
    win.DrawEverythingAgain(popup);
    win.Frame();
    const std::vector<uint32_t> whole = win.Pixels();
    int different = 0;
    for (size_t i = 0; i < whole.size(); ++i) different += partial[i] != whole[i];
    return different;
}

const float kFractions[] = {0.0f, 0.25f, 0.5f, 0.75f, 0.9f};

// A field in two boxes, each at its own fraction of a pixel.
void FieldInTwoBoxes() {
    int cases = 0, wrong = 0, worst = 0, notChanged = 0;
    int64_t mostAsked = 0;
    for (float outer : kFractions) for (float inner : kFractions) for (float own : kFractions) {
        ScreenWindow win;
        auto outerBox = Box(5 + outer, 4 + inner, 140, 100);
        auto innerBox = Box(6 + inner, 5 + own, 120, 80);
        auto field = std::make_shared<Field>(8 + own, 7 + outer, 60 + inner, 20 + own);
        outerBox->AddChild(innerBox);
        innerBox->AddChild(field);
        win.AddChild(outerBox);
        win.Frame();
        const std::vector<uint32_t> before = win.Pixels();

        field->focused = true;
        field->RequestRedraw();
        const int left = LeftBehind(win);
        ++cases;
        wrong += left != 0;
        worst = std::max(worst, left);
        notChanged += win.Pixels() == before;

        field->RequestRedraw();
        win.Frame();
        mostAsked = std::max(mostAsked, field->pixelsAsked);
    }
    std::cerr << "      " << cases << " places, " << wrong << " left something behind, at most "
              << worst << " pixels; at most " << mostAsked << " pixels drawn for a field of 61 x 21\n";
    TEST("the border of a field changes when it is focused", notChanged == 0);
    TEST("focusing a field in two boxes draws all of its border, whatever the fractions", wrong == 0);
    TEST("and hardly more than the field", mostAsked <= 65 * 25);
}

// The same in a popup, which is drawn into a surface of its own.
void FieldInAPopup() {
    int wrong = 0;
    for (float outer : kFractions) for (float own : kFractions) {
        ScreenWindow win;
        win.Frame();
        auto popup = Box(0, 0, 110, 70);
        auto box = Box(6 + outer, 5 + own, 90, 50);
        auto field = std::make_shared<Field>(8 + own, 7 + outer, 60 + own, 20 + outer);
        popup->AddChild(box);
        box->AddChild(field);
        win.OpenPopup(Point2Di(20, 15), *popup, PopupElementSettings());
        win.Frame();
        field->focused = true;
        field->RequestRedraw();
        wrong += LeftBehind(win, popup.get()) != 0;
        win.ClosePopup(*popup, ClosePopupReason::Manual);
    }
    TEST("focusing a field in a popup draws all of its border", wrong == 0);
}

// Moved and resized: neither the old place nor the new one keeps old pixels.
void FieldMoved() {
    int wrong = 0, notMoved = 0;
    for (float outer : kFractions) for (float from : kFractions) for (float to : kFractions) {
        ScreenWindow win;
        auto box = Box(5 + outer, 4 + outer, 140, 100);
        auto field = std::make_shared<Field>(20 + from, 20 + to, 40 + from, 20 + to);
        box->AddChild(field);
        win.AddChild(box);
        win.Frame();
        const std::vector<uint32_t> before = win.Pixels();
        field->SetBounds(Rect2Df(12 + to, 26 + from, 40 + to, 20 + from));
        wrong += LeftBehind(win) != 0;
        notMoved += win.Pixels() == before;
        field->SetBounds(Rect2Df(20 + from, 20 + to, 40 + from, 20 + to));
        wrong += LeftBehind(win) != 0;
    }
    TEST("a field given another place is drawn there", notMoved == 0);
    TEST("a field that moves leaves nothing of itself behind", wrong == 0);
}

} // namespace

int main() {
    {
        ScreenWindow win;
        if (!win.Ready()) {
            TEST("a window stand-in with a screen to draw into", false);
            return 1;
        }
    }
    FieldInTwoBoxes();
    FieldInAPopup();
    FieldMoved();

    std::cerr << "\nPartialRepaintTest: " << testCount << " checks, " << failCount << " failures" << std::endl;
    return failCount;
}

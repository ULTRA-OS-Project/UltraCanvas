// Tests/ControlShapeTest.cpp
// One set of corners, one focus line, one row height. The controls of a form
// are put into a window side by side, in a light and a dark look and with each
// of the three choices of corners, and measured in the picture: the four
// corners of each are those of a frame drawn by itself (DrawControlFrame), and
// the one with the keyboard shows a line two pixels wide along all four sides.
// The controls are made once, before the first choice: a changed setting has
// to reach what is on the screen.
//
// Then the rows of what a control opens - dropdown, auto-complete, font list,
// menu: one height, which grows with the text - and a style that states a
// number of its own, which keeps it.
//
// Buttons, fields and segments had four different corners, dropdown and text
// field declared one they never drew, and the focus was a line of one or two
// pixels, or a second frame inside the first.
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasAutoComplete.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasChip.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasControlFrame.h"
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFontPicker.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasTimePicker.h"
#include "UltraCanvasTimecodeField.h"
#include "UltraCanvasWindow.h"

#include <cmath>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cout << "  [FAIL] a display was required, and " << reason    \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cout << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

constexpr int kWidth = 200, kHeight = 32, kGap = 12;
const Color kGround(180, 60, 200);   // in no theme

bool Near(const Color& a, const Color& b, int by = 6) {
    return std::abs(a.r - b.r) <= by && std::abs(a.g - b.g) <= by && std::abs(a.b - b.b) <= by;
}

// What every control is measured against
struct FrameOnly : UltraCanvasUIElement {
    float radius = ThemeRadius::Control;
    FrameOnly(const std::string& id, float x, float y) : UltraCanvasUIElement(id, x, y, kWidth, kHeight) {}
    void Render(IRenderContext* ctx, const Rect2Df&) override {
        ControlFrame frame;
        frame.face = UltraCanvasTheme::Current().roles.raised;
        frame.border = UltraCanvasTheme::Current().roles.lineStrong;
        frame.radius = radius;
        DrawControlFrame(ctx, GetLocalBounds(), frame);
    }
};

struct Control {
    std::string name;
    std::shared_ptr<UltraCanvasUIElement> element;
};

struct Form {
    std::shared_ptr<UltraCanvasWindow> window;
    std::shared_ptr<UltraCanvasContainer> page;
    std::shared_ptr<FrameOnly> frame, square, stated;
    std::vector<Control> controls;

    Rect2Di Box(const UltraCanvasUIElement& e) const {
        const Rect2Df b = e.GetBoundsInWindow();
        return Rect2Di(static_cast<int>(b.x), static_cast<int>(b.y), static_cast<int>(b.width), static_cast<int>(b.height));
    }
    Color At(int x, int y) const {
        Color c;
        window->GetPixelColor(x, y, c);
        return c;
    }
    void Draw() {
        std::vector<std::shared_ptr<UltraCanvasUIElement>> all = {page, frame, square, stated};
        for (const Control& control : controls) all.push_back(control.element);
        for (int i = 0; i < 2; ++i) DisplayTest::Frame(window, all);
    }
    // The ground seen in the four corners, 12 px each way, one character a pixel.
    std::string Corners(const UltraCanvasUIElement& e) const {
        const Rect2Di b = Box(e);
        std::string seen;
        for (int corner = 0; corner < 4; ++corner)
            for (int y = 0; y < 12; ++y)
                for (int x = 0; x < 12; ++x)
                    seen += Near(At(corner % 2 ? b.x + b.width - 1 - x : b.x + x, corner / 2 ? b.y + b.height - 1 - y : b.y + y), kGround, 40) ? '.' : '#';
        return seen;
    }
    // How many pixels of `line` lie at each side, going inwards.
    std::string Line(const UltraCanvasUIElement& e, const Color& line) const {
        const Rect2Di b = Box(e);
        auto run = [&](int x, int y, int dx, int dy) {
            int n = 0;
            while (n < 8 && Near(At(x + n * dx, y + n * dy), line)) ++n;
            return n;
        };
        const int x = b.x + b.width * 2 / 5, y = b.y + b.height / 2;
        return std::to_string(run(x, b.y, 0, 1)) + std::to_string(run(b.x + b.width - 1, y, -1, 0)) +
               std::to_string(run(x, b.y + b.height - 1, 0, -1)) + std::to_string(run(b.x, y, 1, 0));
    }
};

// A pixel an arc covers by a quarter counts with one face and not with another
// a shade nearer to the ground.
bool Same(const std::string& a, const std::string& b) {
    int off = 0;
    for (size_t i = 0; i < a.size(); ++i) off += a[i] != b[i];
    return off <= 2;
}

// Where two corners differ: '+' covered though the frame shows the ground, 'o' the reverse
void Compare(const std::string& seen, const std::string& wanted) {
    for (int y = 0; y < 12; ++y) {
        std::cout << "         ";
        for (int corner = 0; corner < 4; ++corner) {
            for (int x = 0; x < 12; ++x) {
                const size_t at = static_cast<size_t>(corner * 144 + y * 12 + x);
                std::cout << (seen[at] == wanted[at] ? seen[at] : seen[at] == '#' ? '+' : 'o');
            }
            std::cout << "  ";
        }
        std::cout << "\n";
    }
}

UltraCanvasTheme With(UltraCanvasTheme theme, CornerStyle corners) {
    HostAppearance host;
    host.corners = corners;
    theme.TakeHostShape(host);
    return theme;
}

Form MakeForm(const std::shared_ptr<UltraCanvasWindow>& window) {
    Form form;
    form.window = window;
    form.page = std::make_shared<UltraCanvasContainer>("page", 0, 0, 700, 420);
    form.page->SetBackgroundColor(kGround);
    window->AddChild(form.page);
    int n = 0;
    auto place = [&n](float& x, float& y) {
        x = static_cast<float>(kGap + (n % 3) * (kWidth + kGap));
        y = static_cast<float>(kGap + (n / 3) * (kHeight + kGap));
        ++n;
    };
    float x = 0, y = 0;
    auto add = [&](const std::string& name, const std::shared_ptr<UltraCanvasUIElement>& element) {
        form.page->AddChild(element);
        form.controls.push_back({name, element});
    };
    place(x, y); form.frame = std::make_shared<FrameOnly>("frame", x, y); form.page->AddChild(form.frame);
    place(x, y); form.square = std::make_shared<FrameOnly>("square", x, y); form.square->radius = 0.0f; form.page->AddChild(form.square);
    place(x, y); form.stated = std::make_shared<FrameOnly>("stated", x, y); form.stated->radius = 10.0f; form.page->AddChild(form.stated);

    place(x, y); add("button", std::make_shared<UltraCanvasButton>("button", x, y, kWidth, kHeight, "OK"));
    place(x, y);
    auto mainButton = std::make_shared<UltraCanvasButton>("main", x, y, kWidth, kHeight, "Save");
    mainButton->SetThemeVariant(ButtonVariant::Primary);
    add("button in the accent", mainButton);
    place(x, y); add("text field", std::make_shared<UltraCanvasTextInput>("field", x, y, kWidth, kHeight));
    place(x, y);
    auto dropdown = std::make_shared<UltraCanvasDropdown>("dropdown", x, y, kWidth, kHeight);
    for (const char* item : {"One", "Two", "Three"}) dropdown->AddItem(item);
    dropdown->SetSelectedIndex(0);
    add("dropdown", dropdown);
    place(x, y); add("auto-complete", std::make_shared<UltraCanvasAutoComplete>("auto", x, y, kWidth, kHeight));
    place(x, y); add("spinner", std::make_shared<UltraCanvasSpinner>("spinner", x, y, kWidth, kHeight));
    place(x, y); add("date picker", std::make_shared<UltraCanvasDatePicker>("date", x, y, kWidth, kHeight));
    place(x, y); add("time picker", std::make_shared<UltraCanvasTimePicker>("time", x, y, kWidth, kHeight));
    place(x, y); add("font list", std::make_shared<UltraCanvasFontPicker>("font", x, y, kWidth, kHeight));
    place(x, y); add("tag input", std::make_shared<UltraCanvasTagInput>("tags", x, y, kWidth, kHeight));
    place(x, y); add("timecode field", std::make_shared<UltraCanvasTimecodeField>("timecode", static_cast<int>(x), static_cast<int>(y), kWidth, kHeight));
    place(x, y);
    auto segments = std::make_shared<UltraCanvasSegmentedControl>("segments", x, y, kWidth, kHeight);
    for (const char* item : {"One", "Two"}) segments->AddSegment(item);
    segments->SetSelectedIndex(0);
    add("segments", segments);
    return form;
}

// ===== THE CHECKS =====

void TestShape(UltraCanvasApplication& app, Form& form, const std::string& look, const UltraCanvasTheme& theme) {
    std::vector<std::string> before;
    for (CornerStyle corners : {CornerStyle::Soft, CornerStyle::Square, CornerStyle::Round}) {
        std::cout << "\nThe corners and the focus line, " << look << ", " << NameOf(corners) << "\n";
        UltraCanvasTheme::SetCurrent(With(theme, corners));
        const Color line = UltraCanvasTheme::Current().roles.focus;
        form.window->ClearFocus();
        form.Draw();
        const std::string wanted = form.Corners(*form.frame);
        Check(Same(wanted, form.Corners(*form.square)) == (corners == CornerStyle::Square), "the frame itself: rounded unless square is chosen");
        bool isNew = true;
        for (const std::string& other : before) isNew = isNew && !Same(other, wanted);
        Check(isNew, "... and other than under the other choices");
        before.push_back(wanted);
        for (const Control& control : form.controls) {
            form.window->ClearFocus();
            form.Draw();
            const bool right = Same(form.Corners(*control.element), wanted);
            Check(right, control.name + ": the frame's corners");
            if (!right) Compare(form.Corners(*control.element), wanted);
            const std::string idle = form.Line(*control.element, line);
            // A date picker hands the keyboard on to the field inside it.
            DisplayTest::FocusElement(app, form.window, control.element);
            const bool focused = form.window->GetFocusedElement() != nullptr;
            form.Draw();
            const std::string seen = form.Line(*control.element, line);
            // The accent's face is the line's own colour all the way through.
            const bool line2 = focused && (idle == "0000" || idle == "8888") && seen == "2222";
            Check(line2, control.name + ": two pixels all round with the keyboard" + (line2 ? "" : " (before " + idle + ", after " + seen + (focused ? ")" : ", no focus)")));
            Check(Same(form.Corners(*control.element), wanted), control.name + ": ... along the same corners");
        }
    }
}

void TestStated(Form& form) {
    std::cout << "\nA style that states a number keeps it\n";
    auto button = std::static_pointer_cast<UltraCanvasButton>(form.controls[0].element);
    const ButtonStyle was = button->GetStyle();
    ButtonStyle style = was;
    style.cornerRadius = 10.0f;
    button->SetStyle(style);
    form.window->ClearFocus();
    for (CornerStyle corners : {CornerStyle::Square, CornerStyle::Round}) {
        UltraCanvasTheme::SetCurrent(With(UltraCanvasTheme::Light(), corners));
        form.Draw();
        Check(Same(form.Corners(*button), form.Corners(*form.stated)), std::string("10 px under ") + NameOf(corners));
    }
    button->SetStyle(was);
}

void TestRadii() {
    std::cout << "\nThe choice and its three radii\n";
    struct Row { CornerStyle corners; float control, surface, mark; };
    for (const Row& row : {Row{CornerStyle::Square, 0, 0, 0}, Row{CornerStyle::Soft, 4, 8, 3}, Row{CornerStyle::Round, 8, 12, 5}}) {
        UltraCanvasTheme::SetCurrent(With(UltraCanvasTheme::Light(), row.corners));
        Check(ThemeCorners(ThemeRadius::Control) == row.control && ThemeCorners(ThemeRadius::Surface) == row.surface &&
              ThemeCorners(ThemeRadius::Mark) == row.mark && ThemeCorners(6.0f) == 6.0f,
              std::string(NameOf(row.corners)) + ": control, surface, mark; a number stays a number");
    }
    Check(ThemeCorners(ThemeRadius::Surface, 200, 10) == 5.0f, "never more than half the shorter side");
}

// What each opened list says a row is
struct Rows {
    std::string name;
    std::function<float()> height;
};

void TestRows() {
    std::cout << "\nThe rows of what a control opens\n";
    const std::vector<Rows> lists = {
        {"dropdown", [] { return static_cast<float>(DropdownStyle().RowHeight()); }},
        {"auto-complete", [] { return static_cast<float>(AutoCompleteStyle().RowHeight()); }},
        {"font list", [] { return static_cast<float>(FontPickerStyle().RowHeight()); }},
        {"menu", [] { return static_cast<float>(MenuStyle().RowHeight()); }},
    };
    int last = 0;
    for (double scale : {1.0, 1.5}) {
        UltraCanvasTheme theme = UltraCanvasTheme::Light();
        theme.fonts.scale = scale;
        UltraCanvasTheme::SetCurrent(theme);
        const int wanted = theme.RowHeight();
        Check(wanted > last && wanted >= theme.FontSize(ThemeTextRole::Body) * 96.0 / 72.0 * 1.15, "text at " + std::to_string(static_cast<int>(scale * 100)) + " %: " + std::to_string(wanted) + " px");
        last = wanted;
        for (const Rows& list : lists) Check(list.height() == static_cast<float>(wanted), list.name);
    }
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
}

} // namespace

int main() {
    std::cout << "=== Control Shape Suite ===" << std::endl;
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("ControlShapeTest")) SKIP_ALL("application would not initialise");
    // The theme is the test's, not the one this machine is set to.
    app.SetThemePolicy(ThemePolicy::Own);
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
    WindowConfig cfg;
    cfg.title = "ControlShapeTest";
    cfg.width = 700;
    cfg.height = 420;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);

    TestRadii();
    Form form = MakeForm(window);
    TestShape(app, form, "light", UltraCanvasTheme::Light());
    TestShape(app, form, "dark", UltraCanvasTheme::Dark());
    TestStated(form);
    TestRows();

    std::cout << "\n" << (g_failures ? std::to_string(g_failures) + " failed" : std::string("all passed")) << std::endl;
    return g_failures == 0 ? 0 : 1;
}

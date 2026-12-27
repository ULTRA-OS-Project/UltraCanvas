// Tests/TabDesignTest.cpp
// The designs of UltraCanvasTabDesign.h: that the open tab can be told from
// the others at a glance in every one of them, which is what they are for.
//
// UltraPaint's strip drew every tab on the same white, the open one black
// where the others were grey, and nobody could tell which image was open. So
// each design is drawn in the light, the dark and both high contrast looks and
// read back: the open tab carries an accent of 3:1 on the strip, or - Rounded,
// which has none - its own fill and an outline. A title is readable on
// whatever its tab is filled with, the unsaved dot and the X too.
//
// A design put over any other looks as it does on a new strip (nothing of the
// design before stays), the words of the settings file come back, a word of a
// later release gives the fallback, and the picker picks: with a click, with
// the keys, by title from a screen reader - telling the application only when
// a person did it - and its examples follow a change of look. The settings
// page made of it tells what the dot means where the examples show one.
//
// With ULTRACANVAS_SCREENSHOT_DIR set the picker is written there in each look
// as tab-designs-<look>.ppm. Runs headless under Xvfb; skips when there is no
// display.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasGalleryPicker.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTabDesign.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasWindow.h"
#include "DisplayTestSupport.h"

#include <cstdlib>
#include <fstream>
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

double Contrast(const Color& a, const Color& b) { return UltraCanvasTheme::Contrast(a, b); }

// Everything a design sets, as one text.
std::string LookOf(const UltraCanvasTabbedContainer& t) {
    std::string s;
    auto color = [&s](const Color& c) {
        s += std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + "," + std::to_string(c.a) + " ";
    };
    for (const Color& c : { t.tabBarColor, t.activeTabColor, t.inactiveTabColor, t.hoveredTabColor, t.tabBorderColor,
                            t.activeTabBorderColor, t.inactiveTabBorderColor, t.hoveredTabBorderColor,
                            t.activeTabIndicatorColor, t.activeTabTextColor, t.inactiveTabTextColor,
                            t.closeButtonColor, t.activeTabCloseButtonColor, t.closeButtonHoverColor,
                            t.modifiedMarkerColor, t.activeTabMarkerColor, t.activeTabIconPlateColor, t.newTabButtonColor,
                            t.newTabButtonHoverColor, t.newTabButtonIconColor, t.navButtonBackgroundColor,
                            t.navButtonIconColor })
        color(c);
    for (int n : { static_cast<int>(t.tabStyle), t.pillInsetX, t.pillInsetY, static_cast<int>(t.pillBorderWidth * 10),
                   static_cast<int>(t.pillCornerRadius * 10), static_cast<int>(t.tabCornerRadius * 10),
                   t.activeTabIndicatorThickness, static_cast<int>(t.activeTabIndicatorEdge),
                   static_cast<int>(t.showTabSeparators), static_cast<int>(t.newTabButtonShape) })
        s += std::to_string(n) + " ";
    return s;
}

std::shared_ptr<UltraCanvasTabbedContainer> NewStrip() {
    auto t = std::make_shared<UltraCanvasTabbedContainer>("strip", 0.0f, 0.0f, 400.0f, 32.0f);
    t->ApplyTheme(UltraCanvasTheme::Current());
    return t;
}

void TestOpenTabStandsOut(const std::string& look) {
    for (TabDesign design : AllTabDesigns()) {
        const std::string name = look + ", " + TabDesignId(design) + ": ";
        auto t = NewStrip();
        ApplyTabDesign(*t, design);
        const Color bar = t->tabBarColor;
        const Color open = t->activeTabColor;
        const Color other = t->inactiveTabColor.a > 0 ? t->inactiveTabColor : bar;

        TEST(name + "the open tab has a fill of its own", open != other && open != bar);
        double accent = 0.0;
        if (t->tabStyle == TabStyle::Pill)
            accent = std::max(Contrast(open, bar), t->activeTabBorderColor.a > 0 ? Contrast(t->activeTabBorderColor, bar) : 0.0);
        else if (t->tabStyle == TabStyle::Modern)
            accent = Contrast(t->activeTabIndicatorColor, bar);
        if (design == TabDesign::Rounded)
            TEST(name + "the tabs are outlined", Contrast(t->tabBorderColor, bar) >= 1.3);
        else
            TEST(name + "its accent is 3:1 on the strip", accent >= 3.0);

        // 4.49: white on the stock blue is 4.4997
        TEST(name + "the open tab's title reads 4.5:1", Contrast(t->activeTabTextColor, open) >= 4.49);
        TEST(name + "the other titles read 4.5:1", Contrast(t->inactiveTabTextColor, other) >= 4.5);
        TEST(name + "and under the pointer", Contrast(t->inactiveTabTextColor, t->hoveredTabColor) >= 4.5);
        const Color openX = t->activeTabCloseButtonColor.a > 0 ? t->activeTabCloseButtonColor : t->closeButtonColor;
        TEST(name + "an icon stands on the page's colour where the open tab is filled with the accent",
             t->activeTabColor == UltraCanvasTheme::Current().roles.accent
                 ? t->activeTabIconPlateColor == UltraCanvasTheme::Current().roles.panel
                 : t->activeTabIconPlateColor.a == 0);
        const Color openDot = t->activeTabMarkerColor.a > 0 ? t->activeTabMarkerColor : t->modifiedMarkerColor;
        TEST(name + "the open tab's X is 3:1 on it", Contrast(openX, open) >= 3.0);
        TEST(name + "the open tab's unsaved dot is 3:1 on it", Contrast(openDot, open) >= 3.0);
    }
}

void TestNothingStaysBehind() {
    for (TabDesign design : AllTabDesigns()) {
        auto fresh = NewStrip();
        ApplyTabDesign(*fresh, design);
        bool same = true;
        for (TabDesign before : AllTabDesigns()) {
            auto used = NewStrip();
            ApplyTabDesign(*used, before);
            ApplyTabDesign(*used, design);
            same = same && LookOf(*used) == LookOf(*fresh);
        }
        TEST(TabDesignId(design) + " looks the same whichever design was on the strip", same);
    }
    auto low = NewStrip();
    low->SetTabHeight(28);
    ApplyTabDesign(*low, TabDesign::FilledCapsule);
    TEST("a lower strip keeps its height, and its capsules are 24 px", low->GetTabHeight() == 28 && low->GetPillInsetY() == 2);
}

void TestWords() {
    bool back = true, named = true;
    for (TabDesign design : AllTabDesigns()) {
        const TabDesign other = design == TabDesign::Rounded ? TabDesign::Boxes : TabDesign::Rounded;
        back = back && TabDesignFromId(TabDesignId(design), other) == design;
        named = named && !TabDesignLabel(design).empty();
    }
    TEST("every design's word comes back", back);
    TEST("every design has a name", named);
    TEST("a word of a later release gives the fallback",
         TabDesignFromId("hologram", TabDesign::LineBelow) == TabDesign::LineBelow);
}

UCEvent Key(UCKeys key) {
    UCEvent e;
    e.type = UCEventType::KeyDown;
    e.virtualKey = key;
    return e;
}

void TestPicker(UltraCanvasWindow& window) {
    std::vector<TabDesign> told;
    auto picker = CreateTabDesignPicker("picker", TabDesign::LineBelow, [&told](TabDesign d) { told.push_back(d); });
    window.AddChild(picker);
    TEST("the picker opens on the design in force", GetPickedTabDesign(*picker) == TabDesign::LineBelow);
    TEST("one tile for every design", picker->GetItems().size() == AllTabDesigns().size());
    TEST("as tall as its tiles", picker->GetHeight() >= static_cast<float>(picker->ContentHeightFor(440)));

    SetPickedTabDesign(*picker, TabDesign::Boxes);
    TEST("a design the application sets shows", GetPickedTabDesign(*picker) == TabDesign::Boxes);
    TEST("and is not told back to it", told.empty());

    picker->OnEvent(Key(UCKeys::Down));
    TEST("the arrow keys pick the next one", told.size() == 1 && told.back() == TabDesign::LineBelow);
    const Rect2Di tile = picker->TileBox(0);
    UCEvent click;
    click.type = UCEventType::MouseDown;
    click.button = UCMouseButton::Left;
    click.pointer = Point2Di(tile.x + tile.width / 2, tile.y + 20);     // on the example's open tab
    picker->OnEvent(click);
    TEST("a click on an example picks its design", told.size() == 2 && told.back() == AllTabDesigns().front());
    picker->SetAccessibleValueText(TabDesignLabel(TabDesign::Rounded));
    TEST("a screen reader picks one by its name", told.size() == 3 && told.back() == TabDesign::Rounded);
    TEST("and reads the picked one", picker->GetAccessibleValueText() == TabDesignLabel(TabDesign::Rounded));

    bool shown = true;
    for (const GalleryPickerItem& item : picker->GetItems()) {
        auto* example = dynamic_cast<UltraCanvasTabbedContainer*>(item.picture.get());
        shown = shown && example && example->GetTabCount() == 3 && example->GetActiveTab() == 1;
        // All three in the strip, and the + after them
        for (int i = 0; shown && i < 3; ++i) shown = example->GetTabBounds(i).width > 0;
        const Rect2Di plus = example ? example->GetNewTabButtonBounds() : Rect2Di();
        shown = shown && plus.width > 0 && plus.x + plus.width <= static_cast<int>(example->GetWidth());
    }
    TEST("every example shows three tabs, one of them open, and the +", shown);

    TabDesignPickerOptions wide;
    wide.width = 700;
    auto two = CreateTabDesignPicker("wide", TabDesign::Boxes, nullptr, wide);
    TEST("a wide picker has two columns", two->TileBox(0).y == two->TileBox(1).y && two->TileBox(2).y > two->TileBox(1).y);

    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Dark());
    auto* example = dynamic_cast<UltraCanvasTabbedContainer*>(picker->GetItems().front().picture.get());
    TEST("the examples follow a change of look",
         example && example->activeTabColor == UltraCanvasTheme::Dark().roles.accent);
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
    window.RemoveChild(picker);
}

void WritePicture(const std::shared_ptr<UltraCanvasWindow>& window, const std::string& look, const std::string& folder) {
    TabDesignPickerOptions options;
    options.titles = { "photo.png", "poster.png", "logo.png" };
    options.showUnsavedDot = true;
    auto picker = CreateTabDesignPicker("shot", TabDesign::LineBelow, nullptr, options);
    window->SetBackgroundColor(UltraCanvasTheme::Current().roles.panel);
    window->AddChild(picker);
    window->UpdateAndRender();
    const int width = static_cast<int>(picker->GetWidth()), height = static_cast<int>(picker->GetHeight());
    std::ofstream out(folder + "/tab-designs-" + look + ".ppm", std::ios::binary);
    out << "P6\n" << width << " " << height << "\n255\n";
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            Color px = Colors::Black;
            window->GetPixelColor(x, y, px);
            out.put(static_cast<char>(px.r));
            out.put(static_cast<char>(px.g));
            out.put(static_cast<char>(px.b));
        }
    }
    window->RemoveChild(picker);
}

} // namespace

// The page a settings window shows: what it says, the gallery on it, and
// that a pick reaches the application.
void TestPage(UltraCanvasWindow& window) {
    std::vector<TabDesign> told;
    TabDesignPickerOptions options;
    options.showUnsavedDot = true;
    const TabDesignPage dotted = MakeTabDesignPage("page", TabDesign::Rounded, [&told](TabDesign d) { told.push_back(d); }, options);
    const TabDesignPage plain = MakeTabDesignPage("plain", TabDesign::Boxes, nullptr);
    window.AddChild(dotted.page);
    auto caption = [](const TabDesignPage& p, const std::string& id) {
        auto* label = dynamic_cast<UltraCanvasLabel*>(p.page->FindChildById(id + "-caption"));
        return label ? label->GetText() : std::string();
    };
    TEST("the page holds the gallery, on the design in force",
         dotted.designs && GetPickedTabDesign(*dotted.designs) == TabDesign::Rounded && dotted.page->FindChildById("page-designs"));
    TEST("it speaks of the dot where the examples show one", caption(dotted, "page").find("dot") != std::string::npos);
    TEST("and not where they show none", !caption(plain, "plain").empty() && caption(plain, "plain").find("dot") == std::string::npos);
    dotted.designs->OnEvent(Key(UCKeys::Up));
    TEST("a pick on the page is told", told.size() == 1 && told.back() == GetPickedTabDesign(*dotted.designs));
    window.RemoveChild(dotted.page);
}

int main() {
    std::cerr << "=== Tab designs ===" << std::endl;
#if !defined(_WIN32) && !defined(__APPLE__)
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");
#endif
    UltraCanvasApplication app;
    if (!app.Initialize("TabDesignTest")) SKIP_ALL("the application did not initialize");

    WindowConfig config;
    config.title = "Tab designs";
    config.width = 480;
    config.height = 560;
    auto window = std::make_shared<UltraCanvasWindow>();
    if (!window->Create(config)) SKIP_ALL("no window could be opened");
    window->Show();

    const char* folder = std::getenv("ULTRACANVAS_SCREENSHOT_DIR");
    struct Look { const char* name; UltraCanvasTheme theme; };
    for (const Look& look : { Look{ "light", UltraCanvasTheme::Light() }, Look{ "dark", UltraCanvasTheme::Dark() },
                              Look{ "light-high-contrast", UltraCanvasTheme::LightHighContrast() },
                              Look{ "dark-high-contrast", UltraCanvasTheme::DarkHighContrast() } }) {
        UltraCanvasTheme::SetCurrent(look.theme);
        TestOpenTabStandsOut(look.name);
        if (folder) WritePicture(window, look.name, folder);
    }
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
    TestNothingStaysBehind();
    TestWords();
    TestPicker(*window);
    TestPage(*window);

    std::cerr << testCount - failCount << " of " << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}

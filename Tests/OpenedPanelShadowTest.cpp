// Tests/OpenedPanelShadowTest.cpp
// One shadow under everything a control opens over the page. In a window, in
// a light and a dark look, a menu, a dropdown's list, suggestions, a font
// list, a text area's completions, a calendar and both time panels are opened
// one after the other: each asks for the menu's shadow, the page beside it is
// darker there, as much as beside the menu, and it is the page again once the
// panel is closed - or once its list became shorter. A menu and a completion
// list made before the theme changed open in the new look.
//
// Only menus had one: a dropdown's list lay flat on the page, with nothing
// but a grey line around it, and in a dark look hardly that.
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasAutoComplete.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFontPicker.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasTimePicker.h"
#include "UltraCanvasWindow.h"

#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

#define SKIP_ALL(why)                                                         \
    do {                                                                      \
        const bool required = DisplayTest::DisplayRequired();                 \
        std::cerr << (required ? "FAIL (display required): " : "SKIP: ")      \
                  << why << std::endl;                                        \
        return required ? 1 : 0;                                              \
    } while (0)

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << std::endl;
    if (!condition) ++g_failures;
}

// What the page is painted in: bright enough to lose some of itself.
const Color kPage(200, 200, 200);
constexpr int kWindowWidth = 760, kWindowHeight = 620;

struct Page {
    std::shared_ptr<UltraCanvasWindow> window;
    std::shared_ptr<UltraCanvasContainer> ground;

    void Draw() const {
        for (int i = 0; i < 2; ++i) DisplayTest::Frame(window, {ground});
    }
    int Green(int x, int y) const {
        Color c;
        window->GetPixelColor(x, y, c);
        return c.g;
    }
};

// A panel a control opens: how, and how it closes again.
struct Opened {
    std::string name;
    std::shared_ptr<UltraCanvasUIElement> control;   // on the page while its panel is measured
    std::function<void()> open;
    std::function<void()> close;
};

// What a panel's surface is painted in, just inside its border at the foot (a
// clock has a band in the accent at its top).
Color Inside(const Page& page, const UltraCanvasUIElement& panel) {
    const Rect2Df box = panel.GetBoundsInWindow();
    Color c;
    page.window->GetPixelColor(static_cast<int>(box.x) + 3, static_cast<int>(box.y + box.height) - 12, c);
    return c;
}

std::string Text(const PopupShadow& s) {
    return "alpha " + std::to_string(s.color.a) + ", blur " + std::to_string(s.blur) + ", down " + std::to_string(s.offset.y) +
           ", corners " + std::to_string(static_cast<int>(s.cornerRadius));
}

std::vector<Opened> MakePanels(const Page& page) {
    std::vector<Opened> panels;
    UltraCanvasWindow* window = page.window.get();
    auto add = [&](const std::shared_ptr<UltraCanvasUIElement>& element) { page.ground->AddChild(element); };

    auto menu = std::make_shared<UltraCanvasMenu>("menu", 180, 0);
    menu->SetMenuType(MenuType::PopupMenu);
    for (const char* item : {"Open", "Save", "Print"}) menu->AddItem(MenuItemData::Action(item, [] {}));
    panels.push_back({"menu", nullptr, [menu, window] { menu->OpenMenu(Point2Di(60, 60), *window, PopupElementSettings()); },
                      [menu] { menu->CloseMenu(); }});

    auto dropdown = std::make_shared<UltraCanvasDropdown>("dropdown", 60, 30, 180, 30);
    for (const char* item : {"One", "Two", "Three"}) dropdown->AddItem(item);
    add(dropdown);
    panels.push_back({"dropdown's list", dropdown, [dropdown] { dropdown->OpenDropdown(); }, [dropdown] { dropdown->CloseDropdown(); }});

    auto suggestions = std::make_shared<UltraCanvasAutoComplete>("suggestions", 60, 30, 180, 30);
    for (const char* city : {"Berlin", "Bern", "Bonn"}) suggestions->AddItem(city);
    add(suggestions);
    panels.push_back({"suggestions", suggestions, [suggestions] { suggestions->SetText("B"); suggestions->RefreshSuggestions(); },
                      [suggestions] { suggestions->CloseAutocompletePopup(); }});

    auto fonts = std::make_shared<UltraCanvasFontPicker>("fonts", 60, 30, 180, 30);
    add(fonts);
    panels.push_back({"font list", fonts, [fonts] { fonts->OpenList(); }, [window] { window->CloseAllPopups(); }});

    auto code = std::make_shared<UltraCanvasTextArea>("code", 60, 30, 100, 60);
    code->SetText("re");
    add(code);
    panels.push_back({"text area's completions", code, [code] { code->ShowAutoComplete({"return", "register"}); },
                      [code] { code->HideAutoComplete(); }});

    auto date = std::make_shared<UltraCanvasDatePicker>("date", 60, 30, 180, 30);
    add(date);
    panels.push_back({"calendar", date, [date] { date->OpenCalendar(); }, [window] { window->CloseAllPopups(); }});

    auto spinners = std::make_shared<UltraCanvasTimePicker>("time", 60, 30, 180, 30);
    spinners->SetPopupStyle(TimePickerPopupStyle::Spinners);
    add(spinners);
    panels.push_back({"time panel", spinners, [spinners] { spinners->OpenPopup(); }, [window] { window->CloseAllPopups(); }});

    auto clock = std::make_shared<UltraCanvasTimePicker>("clock", 60, 30, 180, 30);
    clock->SetPopupStyle(TimePickerPopupStyle::Clock);
    add(clock);
    panels.push_back({"clock", clock, [clock] { clock->OpenPopup(); }, [window] { window->CloseAllPopups(); }});
    return panels;
}

void TestEveryPanel(const Page& page, const std::vector<Opened>& panels, const std::string& look, const UltraCanvasTheme& theme) {
    std::cout << "\n" << look << std::endl;
    UltraCanvasTheme::SetCurrent(theme);
    page.ground->SetBackgroundColor(kPage);
    page.Draw();
    PopupShadow menus;
    int menuShade = 0;
    for (const Opened& panel : panels) {
        for (const Opened& other : panels)
            if (other.control) other.control->SetVisible(other.control == panel.control);
        page.Draw();
        panel.open();
        page.Draw();
        PopupElement* top = page.window->GetActivePopupElement();
        if (!top || !top->element) {
            Check(false, panel.name + ": opened");
            continue;
        }
        Check(std::abs(UltraCanvasTheme::Luminance(Inside(page, *top->element)) - UltraCanvasTheme::Luminance(theme.roles.raised)) < 0.02,
              panel.name + ": in this look's colours");
        const PopupShadow shadow = top->element->GetPopupShadow();
        const Rect2Df box = top->element->GetBoundsInWindow();
        // To the right of the panel, far enough down that its upper corner
        // has no part in it: the same for a list of two rows and a calendar.
        const int x = static_cast<int>(box.x + box.width) + 3, y = static_cast<int>(box.y) + 28;
        const int shade = kPage.g - page.Green(x, y);
        if (panel.name == "menu") {
            menus = shadow;
            menuShade = shade;
            Check(shadow.IsVisible(), "the menu has a shadow: " + Text(shadow));
            Check(shadow.color == PopupShadow::OpenedColor(theme.dark), "the one of this look");
            Check(shade > 12, "and the page is darker beside it, by " + std::to_string(shade));
        } else {
            Check(shadow == menus, panel.name + ": the menu's shadow (" + Text(shadow) + ")");
            Check(x < kWindowWidth && std::abs(shade - menuShade) <= 2, panel.name + ": the page is as dark beside it, by " + std::to_string(shade));
        }
        panel.close();
        page.Draw();
        Check(page.window->GetActivePopupElement() == nullptr && page.Green(x, y) == kPage.g, panel.name + ": gone with the panel");
    }
}

// A list grows shorter while it is open: nothing of the longer one stays.
void TestShorterList(const Page& page, const std::shared_ptr<UltraCanvasAutoComplete>& field) {
    std::cout << "\nA list that becomes shorter" << std::endl;
    field->SetVisible(true);
    field->SetText("B");
    field->RefreshSuggestions();
    page.Draw();
    PopupElement* top = page.window->GetActivePopupElement();
    if (!top || !top->element) { Check(false, "the suggestions are open"); return; }
    const Rect2Df tall = top->element->GetBoundsInWindow();
    const int x = static_cast<int>(tall.x + tall.width / 2), y = static_cast<int>(tall.y + tall.height) + 8;
    Check(page.Green(x, y) < kPage.g - 5, "three suggestions: a shadow below them");
    field->SetText("Bo");
    field->RefreshSuggestions();
    page.Draw();
    top = page.window->GetActivePopupElement();
    Check(top && top->element && top->element->GetBoundsInWindow().height < tall.height - 20, "one suggestion: a shorter list");
    Check(page.Green(x, y) == kPage.g, "and the page is clear where the longer one's shadow was");
    field->CloseAutocompletePopup();
    page.Draw();
}

// The same element in the page is no opened panel, and one of its own stays.
void TestOthers() {
    std::cout << "\nWhat is not opened by a control" << std::endl;
    UltraCanvasListView list("list", 0, 0, 100, 100);
    Check(!list.GetPopupShadow().IsVisible(), "a list in the page asks for none");
    MenuStyle style = MenuStyle::Default();
    style.shadowColor = Color(0, 0, 90, 80);
    Check(MenuStyle::FromTheme(UltraCanvasTheme::Dark(), style).shadowColor == Color(0, 0, 90, 80), "a menu's own shadow colour stays under a theme");
    Check(MenuStyle::FromTheme(UltraCanvasTheme::Dark(), MenuStyle::Default()).shadowColor == MenuStyle::Dark().shadowColor &&
              MenuStyle::FromTheme(UltraCanvasTheme::Light(), MenuStyle::Dark()).shadowColor == MenuStyle::Default().shadowColor,
          "the other look's does not");
}

} // namespace

int main() {
    std::cout << "=== Opened Panel Shadow Suite ===" << std::endl;
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("OpenedPanelShadowTest")) SKIP_ALL("application would not initialise");
    // The theme is the test's, not the one this machine is set to.
    app.SetThemePolicy(ThemePolicy::Own);
    UltraCanvasUIElement::SetFollowThemeByDefault(true);
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
    // A popup in a window of its own has the system's shadow, if any.
    UltraCanvasWindowBase::SetPopupsInOwnWindows(false);
    WindowConfig config;
    config.title = "OpenedPanelShadowTest";
    config.width = kWindowWidth;
    config.height = kWindowHeight;
    Page page;
    page.window = CreateWindow(config);
    if (!page.window) SKIP_ALL("window could not be created");
    page.window->Show();
    DisplayTest::ActivateWindow(app, page.window);
    page.ground = std::make_shared<UltraCanvasContainer>("ground", 0, 0, kWindowWidth, kWindowHeight);
    page.window->AddChild(page.ground);

    const std::vector<Opened> panels = MakePanels(page);
    TestEveryPanel(page, panels, "light", UltraCanvasTheme::Light());
    TestEveryPanel(page, panels, "dark", UltraCanvasTheme::Dark());
    TestEveryPanel(page, panels, "light again", UltraCanvasTheme::Light());
    for (const auto& child : page.ground->GetChildren())
        if (auto field = std::dynamic_pointer_cast<UltraCanvasAutoComplete>(child)) TestShorterList(page, field);
    TestOthers();

    std::cout << "\n" << (g_failures ? std::to_string(g_failures) + " failed" : std::string("all passed")) << std::endl;
    return g_failures == 0 ? 0 : 1;
}

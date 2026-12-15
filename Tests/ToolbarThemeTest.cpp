// Tests/ToolbarThemeTest.cpp
// A toolbar's buttons take a theme change whole.
//
// The bug this pins: the toolbar styles every button it holds with SetStyle
// (ApplyButtonAppearance), which stops the button following the theme, and
// the appearance sets only a button's hover, text and disabled colours. A bar
// built under a dark theme and switched to a light one kept its dark faces
// under the light theme's dark text - CoderBox's View > Theme > Light left
// New, Open, Save unreadable. Now the toolbar's ApplyTheme puts the theme
// over each button's face, pressed fill and border first.
//
// No window: OnThemeChanged is what the application's change handler calls on
// every element of its windows.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasToolbar.h"
#include "UltraCanvasTheme.h"

#include <cstdio>
#include <memory>
#include <string>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::printf("  [%s] %s\n", condition ? "PASS" : "FAIL", what.c_str());
    if (!condition) ++g_failures;
}

void Switch(const std::shared_ptr<UltraCanvasToolbar>& bar, const UltraCanvasTheme& theme) {
    UltraCanvasTheme::SetCurrent(theme);
    bar->OnThemeChanged(theme);
}

void TestFacesFollow() {
    std::printf("\n-- a standard button's face, pressed fill and border follow the theme --\n");
    const UltraCanvasTheme dark = UltraCanvasTheme::Dark();
    const UltraCanvasTheme light = UltraCanvasTheme::Light();
    UltraCanvasTheme::SetCurrent(dark);
    auto bar = std::make_shared<UltraCanvasToolbar>("bar", 400, 40);
    auto save = bar->AddButton("save", "Save");
    auto run = bar->AddButton("run", "Run");
    run->SetUseIconAsMask(false);   // an icon in its own colours, as CoderBox's Run

    Check(save->GetStyle().normalColor == dark.roles.raised, "built under Dark: the dark face");

    Switch(bar, light);
    const ButtonStyle& s = save->GetStyle();
    Check(s.normalColor == light.roles.raised, "after Light: the light face");
    Check(s.pressedColor == light.roles.pressed, "after Light: the light pressed fill");
    Check(s.borderColor == light.roles.lineStrong, "after Light: the light border");
    Check(s.normalTextColor == light.roles.ink, "after Light: the light ink");
    Check(s.hoverColor == light.roles.hover, "after Light: the light hover");
    Check(UltraCanvasTheme::Contrast(s.normalTextColor, s.normalColor) >= 4.5, "the text reads on the face");
    Check(!run->GetStyle().useIconAsMask, "an icon in its own colours stays so");
    Check(save->GetStyle().useIconAsMask, "a line icon stays tinted");

    Switch(bar, dark);
    Check(save->GetStyle().normalColor == dark.roles.raised, "and back to Dark: the dark face");
    Check(save->GetStyle().normalTextColor == dark.roles.ink, "and back to Dark: the dark ink");
}

void TestGhostStaysGhost() {
    std::printf("\n-- a ghost button stays without a face --\n");
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
    auto bar = std::make_shared<UltraCanvasToolbar>("bar", 400, 40);
    auto find = bar->AddButton("find", "Find");
    find->SetThemeVariant(ButtonVariant::Ghost);
    Switch(bar, UltraCanvasTheme::Dark());
    Check(find->GetStyle().normalColor == Colors::Transparent, "after Dark: no face");
    Check(find->GetStyle().normalTextColor == UltraCanvasTheme::Dark().roles.ink, "after Dark: the dark ink");
}

void TestFlatStaysFlat() {
    std::printf("\n-- a flat toolbar's buttons stay flat --\n");
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
    auto bar = std::make_shared<UltraCanvasToolbar>("bar", 400, 40);
    ToolbarAppearance flat = bar->GetAppearance();
    flat.style = ToolbarStyle::Flat;
    bar->SetAppearance(flat);
    bar->SetFollowTheme(true);
    auto open = bar->AddButton("open", "Open");
    Switch(bar, UltraCanvasTheme::Dark());
    Check(open->GetStyle().normalColor == Colors::Transparent, "after Dark: no face on a flat bar");
}

} // namespace

int main() {
    std::printf("===== UltraCanvas toolbar theme =====\n");
    UltraCanvasUIElement::SetFollowThemeByDefault(true);
    TestFacesFollow();
    TestGhostStaysGhost();
    TestFlatStaysFlat();
    std::printf("\n%s (%d failure%s)\n", g_failures ? "FAILED" : "ALL PASSED",
                g_failures, g_failures == 1 ? "" : "s");
    return g_failures ? 1 : 0;
}

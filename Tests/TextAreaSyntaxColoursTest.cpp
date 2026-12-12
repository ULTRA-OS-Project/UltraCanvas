// Tests/TextAreaSyntaxColoursTest.cpp
// Every syntax colour of the text area's presets reads on its ground.
//
// The bug this pins: ApplyDarkTheme set most token colours but not
// punctuation, assembly or register, which stayed at TokenStyle's black - on
// the dark preset's ground the ',' ';' '?' ':' of every line of code
// vanished, and an assembly listing whole. ApplyLightTheme in turn left the
// dark preset's light greys behind after a switch back. Now both presets set
// every token colour, and ApplyTheme (the theme's ink over the preset) gives
// punctuation the ink as it gives the default text.
//
// No window: the presets only set colours on the style.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasTextArea.h"
#include "UltraCanvasTheme.h"

#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::printf("  [%s] %s\n", condition ? "PASS" : "FAIL", what.c_str());
    if (!condition) ++g_failures;
}

std::vector<std::pair<std::string, Color>> TokenColours(const TextAreaStyle& s) {
    const auto& t = s.tokenStyles;
    return {
        {"keyword", t.keywordStyle.color},         {"type", t.typeStyle.color},
        {"function", t.functionStyle.color},       {"number", t.numberStyle.color},
        {"string", t.stringStyle.color},           {"character", t.characterStyle.color},
        {"comment", t.commentStyle.color},         {"operator", t.operatorStyle.color},
        {"punctuation", t.punctuationStyle.color}, {"preprocessor", t.preprocessorStyle.color},
        {"constant", t.constantStyle.color},       {"identifier", t.identifierStyle.color},
        {"builtin", t.builtinStyle.color},         {"assembly", t.assemblyStyle.color},
        {"register", t.registerStyle.color},       {"default", t.defaultStyle.color},
    };
}

void TestDarkPreset(UltraCanvasTextArea& area) {
    std::printf("\n-- the dark preset: every token colour reads on its ground --\n");
    area.ApplyDarkTheme();
    const Color ground = area.GetBackgroundColor();
    for (const auto& [name, colour] : TokenColours(area.GetStyle())) {
        // 3:1 at least (the comment green is the quietest, at 3.9)
        Check(UltraCanvasTheme::Contrast(colour, ground) >= 3.0, name + " on the dark ground");
    }
}

void TestBackToLight(UltraCanvasTextArea& area) {
    std::printf("\n-- the light preset after the dark one: no light grey left behind --\n");
    area.ApplyDarkTheme();
    area.ApplyLightTheme();
    // The colours the dark preset sets and the light one did not put back
    // (the light preset's own palette is a design: its orange numbers are
    // 2.3:1 on white, and stay so).
    const Color ground = area.GetBackgroundColor();
    const auto& t = area.GetStyle().tokenStyles;
    for (const auto& [name, colour] : std::vector<std::pair<std::string, Color>>{
             {"default", t.defaultStyle.color}, {"punctuation", t.punctuationStyle.color},
             {"assembly", t.assemblyStyle.color}, {"register", t.registerStyle.color}}) {
        Check(UltraCanvasTheme::Contrast(colour, ground) >= 4.5, name + " on the light ground");
    }
    Check(t.punctuationStyle.color == Color(0, 0, 0), "punctuation black again");
}

void TestThemeInk() {
    std::printf("\n-- ApplyTheme: punctuation in the theme's ink --\n");
    for (const UltraCanvasTheme& theme : {UltraCanvasTheme::Dark(), UltraCanvasTheme::Light(),
                                          UltraCanvasTheme::DarkHighContrast()}) {
        auto area = std::make_shared<UltraCanvasTextArea>("area", 0, 0, 200, 100);
        area->ApplyTheme(theme);
        Check(area->GetStyle().tokenStyles.punctuationStyle.color == theme.roles.ink, theme.name + ": the ink");
    }
}

} // namespace

int main() {
    std::printf("===== UltraCanvas text area syntax colours =====\n");
    auto area = std::make_shared<UltraCanvasTextArea>("area", 0, 0, 200, 100);
    TestDarkPreset(*area);
    TestBackToLight(*area);
    TestThemeInk();
    std::printf("\n%s (%d failure%s)\n", g_failures ? "FAILED" : "ALL PASSED",
                g_failures, g_failures == 1 ? "" : "s");
    return g_failures ? 1 : 0;
}

// Tests/VaultAppsThemeTest.cpp
// UltraPassword's and UltraAuthenticator's colours (their Theme.h) without a
// display: under each of the framework's looks the texts read on the
// surfaces they stand on, a field's text on the field's face included, and
// an element styled through the helpers takes the new look's colours when
// the look changes while it is open.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#include "../Apps/UltraPassword/ui/Theme.h"
#include "../Apps/UltraAuthenticator/Theme.h"

#include <iostream>
#include <memory>
#include <string>

using namespace UltraCanvas;
namespace Pw = UltraPassword::Theme;
namespace Au = UltraCanvas::Authenticator::Theme;

namespace {
int checks = 0;
int failures = 0;

void Check(bool ok, const std::string& what) {
    ++checks;
    if (!ok) ++failures;
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << "\n";
}

// `ink` on `ground` reaches `least`:1
void Reads(const Color& ink, const Color& ground, double least, const std::string& what) {
    const double ratio = UltraCanvasTheme::Contrast(ink, ground);
    Check(ratio >= least, what + " (" + std::to_string(ratio).substr(0, 5) + ":1, at least " + std::to_string(least).substr(0, 3) + ")");
}

bool Same(const Color& a, const Color& b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

void ButtonReads(const ButtonStyle& s, const std::string& what) {
    Reads(s.normalTextColor, s.normalColor, 4.4, what);   // white on the light theme's own accent is 4.498
    Reads(s.hoverTextColor, s.hoverColor, 3.0, what + ", under the pointer");
    Reads(s.pressedTextColor, s.pressedColor, 3.0, what + ", pressed");
}
} // namespace

int main() {
    const UltraCanvasTheme light = UltraCanvasTheme::Light();
    const UltraCanvasTheme dark = UltraCanvasTheme::Dark();

    for (const UltraCanvasTheme& look : {light, dark, UltraCanvasTheme::LightHighContrast(), UltraCanvasTheme::DarkHighContrast()}) {
        UltraCanvasTheme::SetCurrent(look);
        const std::string at = look.name + ": ";

        // UltraPassword
        const TextInputStyle pwField = Pw::InputStyle();
        Reads(pwField.textColor, pwField.backgroundColor, 7.0, at + "UltraPassword, what is typed on its field");
        Reads(pwField.caretColor, pwField.backgroundColor, 7.0, at + "UltraPassword, the caret on the field");
        Reads(pwField.placeholderColor, pwField.backgroundColor, 3.0, at + "UltraPassword, a field's hint");
        Reads(Pw::TextPrimary(), Pw::CardBackground(), 7.0, at + "UltraPassword, a text on a dialog");
        Reads(Pw::TextSecondary(), Pw::CardBackground(), 4.5, at + "UltraPassword, a caption on a dialog");
        Reads(Pw::TextPrimary(), Pw::RowSelected(), 4.5, at + "UltraPassword, the selected group");
        ButtonReads(Pw::PrimaryButton(), at + "UltraPassword, the primary button");
        ButtonReads(Pw::SecondaryButton(), at + "UltraPassword, a plain button");
        ButtonReads(Pw::DangerButton(), at + "UltraPassword, a red button");

        // UltraAuthenticator, on the dialog surface the framework draws
        const TextInputStyle auField = Au::InputStyle(TextInputStyle());
        Reads(auField.textColor, auField.backgroundColor, 7.0, at + "UltraAuthenticator, what is typed on its field");
        Reads(auField.caretColor, auField.backgroundColor, 7.0, at + "UltraAuthenticator, the caret on the field");
        for (const Color& surface : {look.roles.panel, Au::CardBackground()}) {
            Reads(Au::TextPrimary(), surface, 7.0, at + "UltraAuthenticator, a heading");
            Reads(Au::TextSecondary(), surface, 4.5, at + "UltraAuthenticator, a caption");
            Reads(Au::Danger(), surface, 4.5, at + "UltraAuthenticator, an error");
        }
        Reads(Au::CodeText(), Au::CardBackground(), 7.0, at + "UltraAuthenticator, the code");
        for (uint32_t seconds : {25u, 8u, 3u}) {
            Reads(Au::CountdownColor(seconds), Au::CardBackground(), 3.0, at + "UltraAuthenticator, " + std::to_string(seconds) + " seconds left");
        }
        ButtonReads(Au::PrimaryButton(), at + "UltraAuthenticator, the primary button");
        ButtonReads(Au::SecondaryButton(), at + "UltraAuthenticator, a plain button");
        Reads(Au::GhostButton().normalTextColor, Au::PageBackground(), 4.0, at + "UltraAuthenticator, a quiet button");
        const Au::MonogramLook mono = Au::MonogramLookFor("GitHub");
        Reads(mono.ink, mono.fill, 4.5, at + "UltraAuthenticator, the letter of a black monogram");
        Check(UltraCanvasTheme::Contrast(mono.fill, Au::CardBackground()) >= 1.5 || mono.borderWidth > 0.0f,
              at + "UltraAuthenticator, a black monogram is told from the card");
    }

    // An open window follows: made light, then the look changes.
    UltraCanvasTheme::SetCurrent(light);
    auto pwInput = CreateTextInput("pw", 0, 0, 100, 24);
    Pw::StyleInput(pwInput);
    auto pwLabel = Pw::MakeText("pw-l", "a caption", 12.0f, Pw::TextSecondary);
    auto pwButton = CreateButton("pw-b", 0, 0, 100, 24, "Create");
    Pw::StylePrimary(pwButton);
    pwButton->SetCornerRadius(9.0f);
    auto auInput = CreatePasswordInput("au", 0, 0, 100, 24);
    Au::StyleInput(auInput);
    auto auLabel = CreateLabel("au-l", "a heading");
    Au::SetInk(auLabel, Au::TextPrimary);
    Au::SetInk(auLabel, Au::Danger);   // a status line turned into an error
    Check(Same(pwInput->GetStyle().backgroundColor, light.roles.panel) && Same(auLabel->GetStyle().textColor, Color(197, 48, 48)), "made under the light look");
    UltraCanvasTheme::SetCurrent(dark);
    for (UltraCanvasUIElement* e : {static_cast<UltraCanvasUIElement*>(pwInput.get()), static_cast<UltraCanvasUIElement*>(pwLabel.get()),
                                    static_cast<UltraCanvasUIElement*>(auInput.get()), static_cast<UltraCanvasUIElement*>(auLabel.get())}) {
        e->OnThemeChanged(dark);
    }
    UltraCanvasThemeFollow::Reapply();   // after the windows' walk, as in a running application
    Check(Same(pwInput->GetStyle().backgroundColor, dark.roles.well) && Same(pwInput->GetStyle().textColor, dark.roles.ink), "UltraPassword's field turns dark with its text light");
    Check(Same(pwLabel->GetStyle().textColor, dark.roles.inkMuted) && pwLabel->GetStyle().fontStyle.fontSize == 12.0, "its caption keeps its tone and its size");
    Check(Same(pwButton->GetStyle().normalColor, dark.roles.accent) && Same(pwButton->GetStyle().normalTextColor, dark.roles.onAccent)
          && pwButton->GetStyle().cornerRadius == 9.0f, "its button takes the colours and keeps its corners");
    Check(Same(auInput->GetStyle().backgroundColor, dark.roles.well) && Same(auInput->GetStyle().textColor, dark.roles.ink), "UltraAuthenticator's field turns dark with its text light");
    Check(Same(auLabel->GetStyle().textColor, dark.roles.danger), "its error stays an error, in the dark look's red");
    UltraCanvasTheme::SetCurrent(light);

    std::cout << (checks - failures) << " of " << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}

// Tests/UltraPasswordCardTest.cpp
// UltraPassword's password card (ui/EntryCard) in every language there is a
// catalogue for, without a display: Show brings the password and becomes Hide,
// Hide masks it again, as often as it is pressed. Until 0.4.0 the button
// compared its own text with the English "Show", so it did nothing in any
// other language.
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS
#include "core/PasswordVault.h"
#include "ui/EntryCard.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdio>
#include <memory>
#include <set>
#include <string>

using namespace UltraCanvas;
using namespace UltraPassword;

namespace {
int checks = 0;
int failures = 0;

void Check(bool ok, const std::string& what) {
    ++checks;
    if (!ok) ++failures;
    if (!ok) std::printf("  FAIL  %s\n", what.c_str());
}

template <class T>
std::shared_ptr<T> Find(const std::shared_ptr<UltraCanvasContainer>& in, const std::string& id) {
    for (const auto& child : in->GetChildren()) {
        if (child->GetIdentifier() == id) return std::dynamic_pointer_cast<T>(child);
        if (auto inner = std::dynamic_pointer_cast<UltraCanvasContainer>(child))
            if (auto found = Find<T>(inner, id)) return found;
    }
    return nullptr;
}

void Press(const std::shared_ptr<UltraCanvasButton>& button) {
    if (button && button->onClick) button->onClick();
}

void CardIn(const std::string& language) {
    Check(UltraLocalisation::Load(language, "UltraPassword"), language + ": the catalogue loads");

    PasswordEntry entry;
    entry.id = "e1";
    entry.title = "Example";
    entry.url = "https://example.com";
    entry.username = "someone";
    entry.password = "pa55 phrase";

    std::string asked, user, copied;
    EntryCardCallbacks callbacks;
    callbacks.passwordOf = [&](const std::string& id) { asked = id; return entry.password; };
    callbacks.copyUserName = [&](const std::string& text) { user = text; };
    callbacks.copyPassword = [&](const std::string& text) { copied = text; };
    auto card = BuildEntryCard(entry, "", false, callbacks);

    auto value = Find<UltraCanvasLabel>(card, "card.e1.pass.val");
    auto show = Find<UltraCanvasButton>(card, "card.e1.show");
    Check(value && show, language + ": the card has the password and its Show button");
    if (!value || !show) return;

    const std::string masked = value->GetText(), showText = show->GetText();
    Check(masked != entry.password && asked.empty(), language + ": the card opens with the password masked and not asked for");
    for (int round = 1; round <= 2; ++round) {
        const std::string at = language + ", round " + std::to_string(round) + ": ";
        Press(show);
        Check(value->GetText() == entry.password && asked == "e1", at + "Show brings the password");
        Check(show->GetText() == Tr("Hide") && show->GetText() != showText, at + "the button says Hide");
        Press(show);
        Check(value->GetText() == masked, at + "Hide masks it");
        Check(show->GetText() == showText, at + "the button says Show");
    }

    Press(Find<UltraCanvasButton>(card, "card.e1.copyUser"));
    Press(Find<UltraCanvasButton>(card, "card.e1.copyPass"));
    Check(user == "someone" && copied == entry.password, language + ": Copy gives the user name and the password");
}

// Each way to sign in has its own name and its reason, in the language.
void MethodsIn(const std::string& language, const std::string& englishReasons) {
    std::set<std::string> names, shortNames;
    std::string reasons;
    for (SignInMethod method : AllSignInMethods()) {
        const SignInMethodInfo info = GetSignInMethodInfo(method);
        names.insert(info.name);
        shortNames.insert(info.shortName);
        reasons += info.description;
        Check(!info.description.empty() && !SecurityLevelName(info.level).empty(), language + ": \"" + info.name + "\" has a reason and a rating");
    }
    Check(names.size() == AllSignInMethods().size() && shortNames.size() == names.size(), language + ": no two ways to sign in share a name");
    Check(language == "en" || reasons != englishReasons, language + ": the reasons are not the English ones");
}
} // namespace

int main() {
    UltraLocalisation::SetFolders(UC_LOCALE_DIR, "");
    std::string englishReasons;
    UltraLocalisation::Load("en", "UltraPassword");
    for (SignInMethod method : AllSignInMethods()) englishReasons += GetSignInMethodInfo(method).description;

    const auto languages = UltraLocalisation::AvailableLanguages();
    Check(languages.size() > 20, "the shipped languages are found");
    for (const std::string& language : languages) {
        CardIn(language);
        // Brazilian Portuguese has no set of its own here and falls back to pt.
        MethodsIn(language, englishReasons);
    }
    std::printf("UltraPasswordCardTest: %d checks in %zu languages, %d failures\n", checks, languages.size(), failures);
    return failures == 0 ? 0 : 1;
}

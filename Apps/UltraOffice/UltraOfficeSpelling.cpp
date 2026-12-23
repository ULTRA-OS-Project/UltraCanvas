// Apps/UltraOffice/UltraOfficeSpelling.cpp
// See UltraOfficeSpelling.h.
//
// Version: 0.1.0 - out of the spreadsheet tab, for the documents too
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraOfficeSpelling.h"

#include "UltraCanvasSpellChecker.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>

namespace UltraOffice {

using namespace UltraCanvas;

namespace {

// The dictionaries installed, by the name their speakers give the language.
std::vector<SpellLanguageInfo> SpellLanguages() {
    std::vector<SpellLanguageInfo> languages;
    for (SpellLanguageInfo& language : UltraCanvasSpellChecker::Instance().GetAvailableLanguages()) {
        if (!language.isAvailable) continue;
        if (language.nativeName.empty()) language.nativeName = language.displayName.empty() ? language.code : language.displayName;
        languages.push_back(std::move(language));
    }
    std::sort(languages.begin(), languages.end(),
              [](const SpellLanguageInfo& a, const SpellLanguageInfo& b) { return a.nativeName < b.nativeName; });
    return languages;
}

} // namespace

bool StartSpelling(const OfficeSettings& settings) {
    // Read before the checker starts: it starts in the desktop's language,
    // which is then remembered as the one in use.
    const std::string language = settings.GetSpellLanguage();
    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    SpellLanguageDetectionOptions detection = service.GetLanguageDetectionOptions();
    detection.enabled = settings.GetSpellDetectLanguage();
    service.SetLanguageDetectionOptions(detection);
    service.SetAutoCorrectEnabled(settings.GetSpellAutoCorrect());
    if (!service.MakeReady()) return false;
    if (!language.empty()) service.SetLanguage(language);
    return true;
}

void RememberSpelling(OfficeSettings& settings) {
    const UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    settings.SetSpellDetectLanguage(service.GetLanguageDetectionOptions().enabled);
    settings.SetSpellAutoCorrect(service.GetAutoCorrectOptions().enabled);
}

void AddSpellingTools(ToolWriter& writer, const std::string& prefix, ToolPanel panel, bool labelOnBar,
                      std::function<bool()> isChecking, std::function<void(bool on)> check,
                      std::function<void()> focus) {
    writer.Toggle(prefix + "-spelling", "office/spelling.svg", Tr("Check spelling"), Tr("Check spelling"), panel,
                  [isChecking, check]() { check(!isChecking()); }, isChecking).labelOnBar = labelOnBar;

    ToolEntry& dictionary = writer.List(prefix + "-dictionary", Tr("Dictionary"), Tr("Dictionary"), panel);
    dictionary.list.placeholder = Tr("Dictionary");
    dictionary.list.items = [isChecking]() {
        std::vector<std::string> names;
        if (isChecking())
            for (const SpellLanguageInfo& language : SpellLanguages()) names.push_back(language.nativeName);
        return names;
    };
    dictionary.list.choose = [focus](int index) {
        const auto languages = SpellLanguages();
        if (index < 0 || index >= static_cast<int>(languages.size())) return;
        UltraCanvasSpellChecker::Instance().SetLanguage(languages[static_cast<size_t>(index)].code);
        focus();
    };
    dictionary.list.selected = [isChecking]() {
        if (!isChecking()) return -1;
        const std::string current = UltraCanvasSpellChecker::Instance().GetLanguage();
        const auto languages = SpellLanguages();
        for (size_t i = 0; i < languages.size(); ++i)
            if (languages[i].code == current) return static_cast<int>(i);
        return -1;
    };
    dictionary.isEnabled = isChecking;
}

} // namespace UltraOffice

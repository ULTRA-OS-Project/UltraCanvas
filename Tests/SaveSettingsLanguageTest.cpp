// Tests/SaveSettingsLanguageTest.cpp
// The save settings' texts are in the catalogue, so the settings dialog
// shows them in the reader's language.
//
// A format's settings (UltraCanvasFileSaveSettings.cpp) carry their caption,
// their help and their choices as English text, and the dialog shows each
// through Tr. extract_ui_strings.py only reads Tr("...") sites, so the texts
// are named once more for it (SettingTextsForCatalogue). A setting added
// without its texts there would show in English in every language - which
// is what the whole dialog did until 2026-12: "Compression", "Interlaced",
// "Keep transparency" in a German window. This test reads every built-in
// format and fails on a text the English standard catalogue lacks; proper
// names (LZW, PIZ ...) are the same everywhere and are not in it.
//
// Usage: SaveSettingsLanguageTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "UltraCanvasConfig.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasFileSaveSettings.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace UltraCanvas;

namespace {

int checks = 0, failures = 0;

void Check(bool ok, const std::string& what) {
    ++checks;
    if (!ok) { ++failures; std::printf("FAIL: %s\n", what.c_str()); }
}

// Names that read the same in every language.
bool ProperName(const std::string& text) {
    static const std::set<std::string> names = {
        "LZW", "Deflate (ZIP)", "PackBits", "Zstandard", "WebP", "RLE", "ZIP", "PIZ" };
    return names.count(text) != 0;
}

} // namespace

int main() {
    const std::string locale = NormalizePath(GetResourcesDir() + "media/locale");
    std::string catalogue;
    {
        std::ifstream in(PathFromUtf8(locale + "/en/Standard.json"), std::ios::binary);
        std::ostringstream all;
        all << in.rdbuf();
        catalogue = all.str();
    }
    if (catalogue.empty()) {
        std::printf("SaveSettingsLanguageTest: skipped, no catalogue at %s\n", locale.c_str());
        return 0;
    }
    // None of the texts holds a quote or a backslash: the key is the text.
    auto inCatalogue = [&catalogue](const std::string& text) {
        return catalogue.find("\n  \"" + text + "\": ") != std::string::npos;
    };

    std::set<std::string> texts;
    int settings = 0;
    for (const FileSaveFormat& format : UltraCanvasFileLoader::GetSaveFormats()) {
        for (const FileSaveSettingSpec& spec : format.settings) {
            ++settings;
            texts.insert(spec.label);
            if (!spec.help.empty()) texts.insert(spec.help);
            for (const FileSaveChoice& choice : spec.choices) texts.insert(choice.label);
        }
    }
    Check(settings > 20, "the built-in formats have their settings (" + std::to_string(settings) + ")");
    for (const std::string& text : texts) {
        if (ProperName(text)) continue;
        Check(inCatalogue(text), "\"" + text + "\" is in the English standard catalogue (name it in "
                                 "SettingTextsForCatalogue and run extract_ui_strings.py)");
    }
    // The dialog's own texts
    for (const char* text : { "Size:", "Keep proportions", "Defaults", "Width in pixels", "Height in pixels",
                              "{0} settings" }) {
        Check(inCatalogue(text), std::string("\"") + text + "\" is in the English standard catalogue");
    }

    // And a reader of German gets German.
    UltraLocalisation::Reset();
    UltraLocalisation::SetFolders(locale, "");
    UltraLocalisation::Load("en", "Test");
    UltraLocalisation::SetLanguage("de");
    Check(Tr("Keep transparency") == "Transparenz beibehalten", "German: Keep transparency is \"" + Tr("Keep transparency") + "\"");
    Check(Tr("Compression") != "Compression", "German: Compression is \"" + Tr("Compression") + "\"");
    Check(Tr("Size:") != "Size:", "German: Size: is \"" + Tr("Size:") + "\"");
    Check(TrF("{0} settings", "PNG") == "PNG-Einstellungen", "German: the title is \"" + TrF("{0} settings", "PNG") + "\"");
    Check(Tr("LZW") == "LZW", "a proper name stays as written");
    UltraLocalisation::Reset();

    std::printf("SaveSettingsLanguageTest: %d checks, %d failed\n", checks, failures);
    return failures;
}

// Tests/TextOrderTest.cpp
// The order of names: UltraLocalisation::CompareText and CompareNatural, and
// the search of a list's filter: ContainsText.
// - A name with an accent is with its letter ("Übersetzer" before "Zoom"), in
//   capitals or not, and however the accent is written.
// - The letters a language has of its own are where it has them: ä after z in
//   Swedish, with a in German.
// - Names in plain ASCII keep the order the lists had before.
// - It is an order: no three names go round in a circle, in any language, with
//   numbers, marks and broken bytes among them (std::sort needs that).
// - A search finds a text in capitals or not, in every script, however an
//   accent is written, and without it: "uber" finds "Übersetzer", "über" does
//   not find "Ubersetzer".
// Version: 1.1.0 - ContainsText
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using namespace UltraCanvas;

static int testCount = 0;
static int failCount = 0;

static void Check(bool condition, const std::string& what) {
    ++testCount;
    if (condition) return;
    ++failCount;
    std::printf("FAIL: %s\n", what.c_str());
}

// `names` are in the order `language` has them, each before the next.
static void CheckOrder(const char* language, const std::vector<std::string>& names) {
    for (size_t i = 0; i < names.size(); ++i)
        for (size_t j = i + 1; j < names.size(); ++j) {
            const std::string what = std::string(language) + ": " + names[i] + " before " + names[j];
            Check(UltraLocalisation::CompareText(names[i], names[j], language) < 0, what);
            Check(UltraLocalisation::CompareText(names[j], names[i], language) > 0, what + " (asked the other way)");
        }
}

static bool Same(const std::string& a, const std::string& b, const char* language = "de") {
    return UltraLocalisation::CompareText(a, b, language) == 0 && UltraLocalisation::CompareText(b, a, language) == 0;
}

// The order the lists had before, for plain ASCII.
static int AsciiOrder(const std::string& a, const std::string& b) {
    const auto lower = [](std::string s) {
        for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
        return s;
    };
    const int c = lower(a).compare(lower(b));
    return c < 0 ? -1 : c > 0 ? 1 : 0;
}

int main() {
    // ===== WITH THEIR LETTER =====
    CheckOrder("de", {"Apfel", "Äpfel", "Bilder", "Elan", "Élan", "Mail", "Öffnen", "Ordner", "Übersetzer", "Uhr", "Zoom"});
    CheckOrder("en", {"Ångström", "Encoder", "Ünder", "Zebra"});
    CheckOrder("fr", {"cote", "côte", "coté b", "Élan", "été", "zéro"});
    CheckOrder("en", {"resume", "résumé", "Resume 2"});
    CheckOrder("de", {"Strase", "Straße", "Strasse a"});
    CheckOrder("en", {"Ada", "Ægir", "Afrika", "Œuvre", "Of"});
    CheckOrder("nl", {"IJ", "Ĳssel", "Ik"});

    // ===== A LANGUAGE'S OWN LETTERS =====
    CheckOrder("sv", {"Apa", "Zoo", "Åsa", "Ängel", "Öl"});
    CheckOrder("fi", {"Apu", "Zorro", "Åland", "Äiti", "Öljy"});
    CheckOrder("da", {"Aften", "Zebra", "Æble", "Øl", "Å"});
    CheckOrder("nb", {"Avis", "Zoo", "Ærlig", "Øre", "Åre"});
    CheckOrder("es", {"Nube", "Nz", "Ñandú", "Oso"});
    CheckOrder("pl", {"Las", "Lz", "Łódź", "Mama", "Zz", "Źdźbło", "Żaba"});
    CheckOrder("cs", {"Cz", "Čaj", "Den", "Sz", "Šála", "Zz", "Žába"});
    CheckOrder("hu", {"Oz", "Öböl", "Őz", "Pap", "Uz", "Üzem", "Vas"});
    CheckOrder("tr", {"Cz", "Çay", "Dal", "hız", "ılık", "izmir", "Sz", "Şeker"});
    CheckOrder("ro", {"Az", "Ăsta", "Âz", "Ban", "Sz", "Școală", "Tz", "Țară"});
    CheckOrder("vi", {"An", "Ăn", "Ân", "Bà", "Dz", "Đà", "Ơn", "Ưa"});
    CheckOrder("uk", {"Гора", "Ґанок", "Дім", "Еко", "Єва", "Ива", "Ірис", "Їжак", "Йод", "Кіт"});
    CheckOrder("ru", {"Елка", "Ёлка", "Елка б", "Жук", "Игра", "Йога", "Кот"});
    CheckOrder("el", {"Αθήνα", "Άλφα", "Βήτα", "Έψιλον", "Ήτα", "Ωμέγα"});
    CheckOrder("ar", {"أحمد", "بيت", "تمر"});
    Check(UltraLocalisation::CompareText("Ärzte", "Zoom", "de-AT") < 0 && UltraLocalisation::CompareText("Ärzte", "Zoom", "sv-FI") > 0,
          "a tag with a region is its language");

    // ===== THE SAME NAME =====
    Check(Same("ÜBERSETZER", "übersetzer") && Same("ÉLAN", "élan") && Same("ПРИВЕТ", "привет") && Same("ΟΔΟΣ", "οδος"),
          "capitals make no difference");
    Check(Same("\xC3\x9C" "bersetzer", "U\xCC\x88" "bersetzer") && Same("Åsa", "A\xCC\x8A" "sa", "sv") &&
          Same("Йод", "И\xCC\x86" "од", "ru") && Same("ệ", "e\xCC\xA3\xCC\x82", "vi") && Same("ệ", "e\xCC\x82\xCC\xA3", "vi"),
          "an accent written as a character of its own, as in macOS' file names");
    Check(!Same("Elan", "Élan") && !Same("a", "b") && Same("", ""), "an accent does make one");

    // ===== NUMBERS =====
    const auto natural = [](const char* a, const char* b) { return UltraLocalisation::CompareNatural(a, b, "de"); };
    Check(natural("Teil 2", "Teil 10") < 0 && natural("Teil 10", "Teil 2") > 0 && natural("Teil 007", "teil 7") == 0,
          "a number is the number it is");
    Check(natural("Übung 9", "Übung 10") < 0 && natural("Übung 10", "Zettel 1") < 0, "... among accents too");
    Check(natural("99999999999999999999998", "99999999999999999999999") < 0, "... of any length");
    Check(UltraLocalisation::CompareText("Teil 2", "Teil 10", "de") > 0, "and CompareText takes digits as letters");

    // ===== WITHOUT A LANGUAGE NAMED: THE INTERFACE'S =====
    UltraLocalisation::Load("sv", "");
    Check(UltraLocalisation::CompareText("Ängel", "Zoo") > 0, "a Swedish interface has ä after z");
    UltraLocalisation::Load("de", "");
    Check(UltraLocalisation::CompareText("Ängel", "Zoo") < 0, "a German one with a");

    // ===== AN ORDER, IN EVERY LANGUAGE =====
    const std::vector<std::string> pieces = {
        "a", "A", "ä", "Å", "A\xCC\x8A", "æ", "z", "Z", "ß", "s", "ss", "i", "I", "ı", "İ", "ĳ", "ö", "ő", "ø", "л", "й", "и", "ї", "і",
        "أ", "ا", "ء", "و", "が", "か", "漢", "😀", " ", "-", "0", "1", "7", "10", "007",
        "\xE2\x80\x8E", "\xCC\x81", "\xC3", "\xFF", "\xE2\x82", "\xC0\xB5", "\xE0\x80\xB5", "\xF7\xBF\xBF\xBF"};
    std::mt19937 random(20261227);
    int circles = 0, asymmetric = 0;
    for (const char* language : {"de", "sv", "da", "tr", "pl", "vi", "uk", "ar", "hu"}) {
        std::vector<std::string> names;
        for (int i = 0; i < 100; ++i) {
            std::string name;
            for (unsigned n = random() % 5; n > 0; --n) name += pieces[random() % pieces.size()];
            names.push_back(name);
        }
        for (const bool numbers : {false, true}) {
            const auto compare = [&](const std::string& a, const std::string& b) {
                return numbers ? UltraLocalisation::CompareNatural(a, b, language) : UltraLocalisation::CompareText(a, b, language);
            };
            std::vector<std::vector<int>> c(names.size(), std::vector<int>(names.size()));
            for (size_t i = 0; i < names.size(); ++i)
                for (size_t j = 0; j < names.size(); ++j) c[i][j] = compare(names[i], names[j]);
            for (size_t i = 0; i < names.size(); ++i)
                for (size_t j = 0; j < names.size(); ++j) {
                    if (c[i][j] != -c[j][i]) ++asymmetric;
                    for (size_t k = 0; k < names.size(); ++k)
                        if (c[i][j] <= 0 && c[j][k] <= 0 && (c[i][k] > 0 || (c[i][k] == 0 && (c[i][j] < 0 || c[j][k] < 0)))) ++circles;
                }
        }
    }
    Check(asymmetric == 0, "a before b is b after a: " + std::to_string(asymmetric));
    Check(circles == 0, "no three names go round in a circle: " + std::to_string(circles));
    Check(UltraLocalisation::CompareNatural("\xE2\x80\x8E" "5", "10", "de") < 0, "a number behind a direction mark is a number");

    // ===== PLAIN ASCII, AS BEFORE =====
    int changed = 0;
    for (int i = 0; i < 200000; ++i) {
        std::string a, b;
        for (unsigned n = random() % 6; n > 0; --n) a += static_cast<char>(1 + random() % 126);
        for (unsigned n = random() % 6; n > 0; --n) b += static_cast<char>(1 + random() % 126);
        if (UltraLocalisation::CompareText(a, b, i % 2 ? "sv" : "de") != AsciiOrder(a, b)) ++changed;
    }
    Check(changed == 0, "plain names are in the order they were in: " + std::to_string(changed));

    // ===== A SEARCH =====
    const auto found = [](const char* text, const char* part) {
        Check(UltraLocalisation::ContainsText(text, part), std::string("\"") + part + "\" is in \"" + text + "\"");
    };
    const auto missing = [](const char* text, const char* part) {
        Check(!UltraLocalisation::ContainsText(text, part), std::string("\"") + part + "\" is not in \"" + text + "\"");
    };
    found("Übersetzer", "über");
    found("übersetzer", "ÜBER");
    found("Der Übersetzer", "ÜBERSETZER");
    found("U\xCC\x88" "bersetzer", "über");                  // the accent a character of its own
    found("Übersetzer", "u\xCC\x88" "ber");
    found("Łódź", "łÓDŹ");
    found("Привет, мир", "ПРИВЕТ");
    found("σοφος", "ΣΟΦΟΣ");                                 // ς and σ have one capital
    found("Straße", "STRAẞE");
    found("İstanbul", "istanbul");                           // the capital i of Turkish, in any language
    found("IĞDIR", "ığdır");
    found("საქართველო", "ᲡᲐᲥᲐᲠᲗᲕᲔᲚᲝ");                      // Georgian, Adlam, full-width: the table's runs
    found("𞤆𞤵𞤤𞤢𞤪", "𞤨𞤓𞤂𞤀𞤈");
    found("ＡＢＣ", "ａｂｃ");
    found("한국어", "국어");
    found("שָׁלוֹם", "שלום");                                   // most texts leave the points out
    found("مُحَمَّد", "محمد");
    found("soft\xC2\xADhyphen", "softhyphen");               // unseen
    found("a\xC2\xA0" "b", "a b");
    found("aaab", "aab");                                    // a start that fails holds the next one
    found("Übersetzer", "");
    found("", "");
    found("Übersetzer", "uber");                              // an accent may be left out
    found("cafe\xCC\x81 noir", "CAFE N");
    found("Łódź", "lodz");
    found("Đà Nẵng", "da nang");
    found("Приём", "прием");
    found("أحمد", "احمد");
    found("Ấn", "â");                                         // one of two typed
    found("Straße", "strasse");                              // and two letters written as one
    found("Straße", "stras");
    found("Ærø", "aero");
    missing("Ubersetzer", "über");                            // but one that is typed has to be there
    missing("ân", "ấ");
    missing("aà", "àa");
    missing("Strasse", "straße");
    missing("йод", "иод");                                    // letters with a key of their own
    missing("її", "і");
    missing("がく", "かく");
    missing("Übersetzer", "übersetzers");
    missing("", "a");
    Check(UltraLocalisation::StartsWithText("Übersetzer", "uber") && UltraLocalisation::StartsWithText("Übersetzer", "") &&
              !UltraLocalisation::StartsWithText("Der Übersetzer", "über") && !UltraLocalisation::StartsWithText("Üb", "über"),
          "a text starts with a part, or not");
    int differently = 0;
    for (int i = 0; i < 200000; ++i) {
        std::string text, part;
        for (unsigned n = random() % 12; n > 0; --n) text += "aAbBzZ09 _-%"[random() % 12];
        for (unsigned n = random() % 4; n > 0; --n) part += "aAbBzZ09 _-%"[random() % 12];
        const auto lower = [](std::string s) {
            for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
            return s;
        };
        if (UltraLocalisation::ContainsText(text, part) != (lower(text).find(lower(part)) != std::string::npos)) ++differently;
    }
    Check(differently == 0, "plain texts are found as before: " + std::to_string(differently));
    for (int i = 0; i < 20000; ++i) {                        // broken bytes: an answer, and no reading past the end
        std::string text, part;
        for (unsigned n = random() % 8; n > 0; --n) text += static_cast<char>(random() % 256);
        for (unsigned n = random() % 3; n > 0; --n) part += static_cast<char>(random() % 256);
        if (!UltraLocalisation::ContainsText(text, text)) ++differently;
        UltraLocalisation::ContainsText(text, part);
    }
    Check(differently == 0, "every text is in itself: " + std::to_string(differently));

    // ===== A LARGE FOLDER =====
    std::vector<std::string> many;
    for (int i = 0; i < 100000; ++i) many.push_back((i % 3 ? "Bericht " : "Übersicht ") + std::to_string(random() % 1000000) + ".pdf");
    const auto start = std::chrono::steady_clock::now();
    std::stable_sort(many.begin(), many.end(), [](const std::string& a, const std::string& b) { return UltraLocalisation::CompareText(a, b) < 0; });
    std::printf("100000 names sorted in %lld ms\n", static_cast<long long>(
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count()));
    const auto searched = std::chrono::steady_clock::now();
    const auto hits = std::count_if(many.begin(), many.end(), [](const std::string& s) { return UltraLocalisation::ContainsText(s, "über"); });
    std::printf("... and searched in %lld ms\n", static_cast<long long>(
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - searched).count()));
    Check(hits == 33334, "every third name is found: " + std::to_string(hits));
    Check(many.front().rfind("Bericht ", 0) == 0 && many.back().rfind("Übersicht ", 0) == 0, "... in order");

    UltraLocalisation::Reset();
    std::printf("TextOrderTest: %d checks, %d failed\n", testCount, failCount);
    return failCount == 0 ? 0 : 1;
}

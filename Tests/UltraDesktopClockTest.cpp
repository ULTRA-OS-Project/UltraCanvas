// Tests/UltraDesktopClockTest.cpp
// The toolbar's clock of UltraDesktop: its settings across a save and taken
// over from a file that still names one of the five types, the date without
// its year and the name of the day as each region writes them, and which
// parts the clock puts on an upright bar, a lying one and in the panel, and
// that enlarged, as the settings show it, it cuts no name of a day.
// Version: 1.1.0 - the names of the days, enlarged
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraDesktopSettings.h"
#include "UltraDesktopToolbarClock.h"

#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasRenderContext.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <iostream>
#include <string>
#include <utility>

using namespace UltraCanvas;
using namespace UltraDesktop;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

void TestSettings() {
    std::cout << "The clock's settings\n";
    DesktopSettings settings, loaded;
    Check(settings.clock.design == "classic" && settings.clock.seconds && settings.clock.hours == "region" &&
                  settings.clock.date == "short" && settings.clock.weekday == "none",
          "at first the dial over the date, as the bar always had it");
    settings.clock = {"daynight", false, "12", "year", "long"};
    Check(loaded.FromJson(settings.ToJson()) && loaded.clock == settings.clock, "kept across a save");
    Check(loaded.FromJson(R"({"clock":{"design":"sundial","seconds":false,"hours":"10","date":"","weekday":"x"}})") &&
                  loaded.clock.design == "classic" && !loaded.clock.seconds && loaded.clock.hours == "region" &&
                  loaded.clock.date == "short" && loaded.clock.weekday == "none",
          "what the file has wrong is the default, the rest is read");
    const auto from = [](const std::string& style) {
        DesktopSettings old;
        old.FromJson("{\"clockStyle\":\"" + style + "\"}");
        return old.clock;
    };
    Check(from("analog-date") == ClockSettings() && from("nonsense") == ClockSettings(), "an older file: the dial with the date");
    Check(from("analog").design == "classic" && from("analog").date == "none", "the dial alone");
    Check(from("digital-date").design == "figures" && from("digital-date").date == "short" && !from("digital-date").seconds,
          "the figures with the date");
    Check(from("digital").date == "none" && !from("digital").seconds, "the figures alone");
    Check(from("digital-seconds").design == "figures" && from("digital-seconds").seconds &&
                  from("digital-seconds").date == "none",
          "the figures with the seconds");
    settings.widgets.board.clear();
    settings.widgets.AddWidget("clock").seconds = false;
    settings.widgets.AddWidget("clock").display = "segments";
    Check(loaded.FromJson(settings.ToJson()) && loaded.widgets.board.size() == 2 && !loaded.widgets.board[0].seconds &&
                  loaded.widgets.board[1].seconds && loaded.widgets.board[1].display == "segments",
          "a clock card without the seconds, and one with a new design");
}

void TestWords() {
    std::cout << "The date and the day\n";
    Check(DatePatternWithoutYear("dd.MM.yyyy") == "dd.MM." && DatePatternWithoutYear("dd.MM.yy") == "dd.MM.", "28.12.");
    Check(DatePatternWithoutYear("dd/MM/yyyy") == "dd/MM" && DatePatternWithoutYear("M/d/yy") == "M/d", "28/12 and 12/28");
    Check(DatePatternWithoutYear("yyyy-MM-dd") == "MM-dd" && DatePatternWithoutYear("y. MM. dd.") == "MM. dd.",
          "a year in front goes with what follows it");
    Check(DatePatternWithoutYear("MMMM d, y") == "MMMM d" && DatePatternWithoutYear("d 'de' MMMM 'de' y") == "d 'de' MMMM",
          "and one at the end with what leads to it");
    std::tm day = {};
    day.tm_year = 126;
    day.tm_mon = 11;
    day.tm_mday = 28;
    day.tm_wday = 1;
    UltraLocalisation::SetLanguage("en");
    UltraLocalisation::OverrideSystemFormats(UltraLocalisation::LanguageFormats("en"));
    Check(ClockDateWords("short", day) == "Dec 28", "English: " + ClockDateWords("short", day));
    Check(ClockDateWords("numbers", day) == "12/28", "in figures: " + ClockDateWords("numbers", day));
    Check(ClockWeekdayWords("long", day) == "Monday" && !ClockWeekdayWords("short", day).empty() &&
                  ClockWeekdayWords("short", day).size() < 4,
          "the day: Monday, " + ClockWeekdayWords("short", day));
    Check(ClockDateWords("none", day).empty() && ClockWeekdayWords("none", day).empty(), "neither when they are off");
    // Every region has a day and a month without the year, and no stray sign.
    bool good = true;
    for (const char* tag : {"de", "fr", "es", "it", "nl", "pl", "cs", "hu", "sv", "fi", "pt", "ru", "ja", "zh", "ko", "tr", "lt"}) {
        const auto formats = UltraLocalisation::LanguageFormats(tag);
        UltraLocalisation::OverrideSystemFormats(formats);
        for (const char* kind : {"short", "numbers"}) {
            const std::string words = ClockDateWords(kind, day);
            const bool fine = words.find("28") != std::string::npos && words.find("2026") == std::string::npos &&
                              words.find("26") == std::string::npos && words.front() != ' ' && words.front() != '.' &&
                              words.back() != '/' && words.back() != '-' && words.back() != ',' && words.back() != ' ';
            if (!fine) std::cout << "         " << tag << ' ' << kind << ": \"" << words << "\"\n";
            good = good && fine;
        }
    }
    Check(good, "seventeen regions write it without the year");
    UltraLocalisation::OverrideSystemFormats(UltraLocalisation::LanguageFormats("de"));
    Check(ClockDateWords("numbers", day) == "28.12." && ClockDateWords("year", day).find("26") != std::string::npos,
          "German figures: " + ClockDateWords("numbers", day) + ", " + ClockDateWords("year", day));
}

// The text of a part of the clock, "-" when the clock has no such part.
std::string Words(UltraDesktopToolbarClock& clock, const std::string& name) {
    auto* label = dynamic_cast<UltraCanvasLabel*>(clock.Element()->FindChildById("Clock." + name));
    return label ? label->GetText() : "-";
}

void TestParts() {
    std::cout << "The clock on the bars\n";
    const ClockColors colors{Colors::Black, Colors::White, Colors::Gray, Colors::Blue};
    const std::tm now = ClockNow();
    ClockSettings both = {"station", true, "24", "numbers", "long"};
    ClockSettings neither = {"station", false, "24", "none", "none"};
    for (const ClockPlace place : {ClockPlace::Upright, ClockPlace::Lying, ClockPlace::Panel}) {
        const std::string where = place == ClockPlace::Upright ? "upright" : place == ClockPlace::Lying ? "lying" : "panel";
        UltraDesktopToolbarClock clock("Clock", place, colors);
        clock.Show(both);
        Check(Words(clock, "Weekday") == ClockWeekdayWords("long", now) && Words(clock, "Date") == ClockDateWords("numbers", now),
              where + ": a dial with the day and the date");
        both.design = "figures";
        clock.Show(both);
        const std::string day = ClockWeekdayWords("long", now), date = ClockDateWords("numbers", now);
        Check(place == ClockPlace::Upright ? Words(clock, "Weekday") == day && Words(clock, "Date") == date
                                           : Words(clock, "Weekday") == "-" && Words(clock, "Date") == day + ", " + date,
              where + ": figures with both, in one line where there is only one");
        both.design = "station";
        clock.Show(neither);
        Check(Words(clock, "Weekday") == "-" && Words(clock, "Date") == "-", where + ": the clock alone");
    }
}

// Whether the day of the clock is drawn whole, drawn offscreen: as wide as its
// box at most, at the size the label has chosen.
bool IsDayWhole(IRenderContext& ctx, UltraDesktopToolbarClock& clock, const std::string& day) {
    auto* label = dynamic_cast<UltraCanvasLabel*>(clock.Element()->FindChildById("Clock.Weekday"));
    if (!label) return false;
    label->SetText(day);
    const Rect2Df all(0, 0, 400, 400);
    clock.Element()->Arrange(all, CSSLayout::LayoutContext());
    label->Render(&ctx, all);
    auto words = ctx.CreateTextLayout(day, false);
    FontStyle font = label->GetStyle().fontStyle;
    font.fontSize = label->GetShownFontSize();
    words->SetFontStyle(font);
    words->SetExplicitWidth(-1);
    const bool whole = words->GetLayoutWidth() <= label->GetLocalContentRect().width;
    if (!whole) {
        std::cout << "         \"" << day << "\" at " << font.fontSize << " needs " << words->GetLayoutWidth() << " of "
                  << label->GetLocalContentRect().width << "\n";
    }
    return whole;
}

void TestEnlarged() {
    std::cout << "The clock enlarged, as its settings show it\n";
    const ClockColors colors{Colors::Black, Colors::White, Colors::Gray, Colors::Blue};
    const ClockSettings settings = {"station", true, "24", "numbers", "long"};
    auto ctx = CreateRenderContext(Size2Di(400, 400), nullptr);
    for (const auto& [place, scale] : {std::pair(ClockPlace::Upright, 3.0f), std::pair(ClockPlace::Panel, 1.6f)}) {
        UltraDesktopToolbarClock clock("Clock", place, colors, scale);
        clock.Show(settings);
        bool whole = true;
        // The longest names a week has: German, English, Hungarian, Greek,
        // Polish, Portuguese, Russian.
        for (const char* day : {"Donnerstag", "Wednesday", "csütörtök", "Παρασκευή", "poniedziałek", "segunda-feira", "понедельник"}) {
            whole = IsDayWhole(*ctx, clock, day) && whole;
        }
        Check(whole, std::string(place == ClockPlace::Upright ? "upright" : "panel") + ": the longest names of a day are whole");
    }
}

} // namespace

int main() {
    TestSettings();
    TestWords();
    TestParts();
    TestEnlarged();
    std::cout << (g_failures ? "FAILED: " + std::to_string(g_failures) : std::string("All tests passed")) << "\n";
    return g_failures ? 1 : 0;
}

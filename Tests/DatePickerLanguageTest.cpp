// Tests/DatePickerLanguageTest.cpp
// The calendar view's weekday and month names follow the language: from
// the standard set's context entries at construction, again when the
// language changes while the view exists, and not at all once the
// application set names of its own. The hints of the date picker, the range
// picker and the time picker do the same.
// A right-to-left hint keeps its margin from the date picker's button.
// No display: the view and the fields are built, not shown.
// Version: 1.2.0 - the margin of a right-to-left hint
// Version: 1.1.0 - the hints of the date, range and time pickers
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTimePicker.h"
#include "UltraCanvasRenderContext.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraCanvasPathUtf8.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

using namespace UltraCanvas;
namespace fs = std::filesystem;

static int testCount = 0, failCount = 0;
static void Check(bool ok, const char* what) {
    ++testCount;
    if (!ok) { ++failCount; std::printf("FAIL: %s\n", what); }
}

int main() {
    const fs::path root = fs::temp_directory_path() / ("datepicker-language-test-" + std::to_string(static_cast<long long>(std::rand())));
    const fs::path shipped = root / "locale";
    std::error_code ec;
    fs::create_directories(shipped / "de", ec);
    {
        std::ofstream out(shipped / "de" / "Standard.json", std::ios::binary);
        out << "{ \"@language\": \"de\", \"weekday|Mo\": \"Mo\", \"weekday|Su\": \"So\", \"month|May\": \"Mai\", \"month-short|Mar\": \"März\", \"Select a date\": \"Datum wählen\", "
               "\"Select time\": \"Uhrzeit wählen\", \"stay|Check-in\": \"Anreise\", \"stay|Check-out\": \"Abreise\" }";
    }
    UltraLocalisation::Reset();
    UltraLocalisation::SetFolders(PathToUtf8(shipped), "");
    UltraLocalisation::Load("en", "Test");

    auto view = std::make_shared<UltraCanvasCalendarView>("cal", 0, 0, 300, 300);
    Check(view->GetWeekdayNames().size() == 7 && view->GetWeekdayNames()[0] == "Su", "English names at construction");
    Check(view->GetMonthNamesLong()[4] == "May", "English month");

    UltraLocalisation::SetLanguage("de");
    Check(view->GetWeekdayNames()[0] == "So" && view->GetWeekdayNames()[1] == "Mo", "the names follow a language switch");
    Check(view->GetMonthNamesLong()[4] == "Mai" && view->GetMonthNamesShort()[2] == "März", "months too");
    Check(view->GetMonthNamesLong()[0] == "January", "an entry the catalogue lacks stays English");

    auto own = std::make_shared<UltraCanvasCalendarView>("cal2", 0, 0, 300, 300);
    Check(own->GetWeekdayNames()[0] == "So", "a view built in German starts German");
    own->SetWeekdayNames({"a", "b", "c", "d", "e", "f", "g"});
    UltraLocalisation::SetLanguage("en");
    Check(own->GetWeekdayNames()[0] == "a", "names set by the application stay through a switch");
    Check(view->GetWeekdayNames()[0] == "Su", "... while a view without its own follows");

    // The picker's hint: in English now, "Datum wählen" in German.
    const auto shown = [](const UltraCanvasContainer& picker) {   // what the field in it was given
        for (const auto& child : picker.GetChildren())
            if (auto field = std::dynamic_pointer_cast<UltraCanvasTextInput>(child)) return field->GetPlaceholder();
        return std::string();
    };
    auto picker = std::make_shared<UltraCanvasDatePicker>("date", 0, 0, 160, 28);
    auto hinted = std::make_shared<UltraCanvasDatePicker>("date2", 0, 0, 160, 28);
    hinted->SetPlaceholder("Due date");
    Check(picker->GetPlaceholder() == "Select a date" && shown(*picker) == "Select a date", "the hint in English");
    UltraLocalisation::SetLanguage("de");
    Check(picker->GetPlaceholder() == "Datum wählen" && shown(*picker) == "Datum wählen",
          "the hint follows a language switch, in the field too");
    Check(hinted->GetPlaceholder() == "Due date" && shown(*hinted) == "Due date",
          "a hint set by the application stays");
    auto german = std::make_shared<UltraCanvasDatePicker>("date3", 0, 0, 160, 28);
    Check(shown(*german) == "Datum wählen", "a picker built in German starts German");
    UltraLocalisation::SetLanguage("en");

    // The time picker's hint.
    auto time = std::make_shared<UltraCanvasTimePicker>("time", 0, 0, 160, 28);
    auto hintedTime = std::make_shared<UltraCanvasTimePicker>("time2", 0, 0, 160, 28);
    hintedTime->SetPlaceholder("Opens at");
    Check(shown(*time) == "Select time", "the time picker's hint in English");
    Check(shown(*hintedTime) == "Opens at", "a hint set later reaches the time picker's field");
    UltraLocalisation::SetLanguage("de");
    Check(time->GetPlaceholder() == "Uhrzeit wählen" && shown(*time) == "Uhrzeit wählen",
          "the time picker's hint follows a language switch, in the field too");
    Check(hintedTime->GetPlaceholder() == "Opens at" && shown(*hintedTime) == "Opens at",
          "a time picker's hint set by the application stays");
    UltraLocalisation::SetLanguage("en");

    // The range picker's two labels, as two fields and as one.
    const auto labels = [&](const UltraCanvasDateRangePicker& range) {   // the hints of its fields, joined
        std::string all;
        for (const auto& child : range.GetChildren())
            if (auto field = std::dynamic_pointer_cast<UltraCanvasDatePicker>(child))
                all += (all.empty() ? "" : "/") + shown(*field);
        return all;
    };
    auto two = CreateDateRangePicker("two", 0, 0, 320, 28, DateRangePickerMode::TwoFields);
    auto one = CreateDateRangePicker("one", 0, 0, 320, 28, DateRangePickerMode::SingleField);
    auto trip = CreateDateRangePicker("trip", 0, 0, 320, 28, DateRangePickerMode::TwoFields);
    trip->SetFieldLabels("From", "To");
    Check(labels(*two) == "Check-in/Check-out" && labels(*one) == "Check-in - Check-out", "the range labels in English");
    UltraLocalisation::SetLanguage("de");
    Check(labels(*two) == "Anreise/Abreise" && labels(*one) == "Anreise - Abreise", "the range labels follow a language switch");
    Check(labels(*trip) == "From/To", "labels set by the application stay");
    two->SetMode(DateRangePickerMode::SingleField);
    trip->SetMode(DateRangePickerMode::SingleField);
    Check(labels(*two) == "Anreise - Abreise" && labels(*trip) == "From - To", "... and through a change of the mode");
    UltraLocalisation::SetLanguage("en");
    Check(labels(*two) == "Check-in - Check-out", "the rebuilt field follows as well");
    for (auto* timePicker : {&time, &hintedTime}) timePicker->reset();
    for (auto* rangePicker : {&two, &one, &trip}) rangePicker->reset();

    // A right-to-left hint starts at the right: as far from the line beside
    // the button as a left-to-right one is from the left edge.
    auto ctx = CreateRenderContext(Size2Di(200, 40), nullptr);
    auto placed = std::make_shared<UltraCanvasDatePicker>("placed", 0, 0, 160, 28);
    const float line = 160.0f - placed->GetStyle().buttonWidth;
    const float margin = placed->GetStyle().paddingLeft;
    const auto textArea = [&]() {   // where the field in it is, drawn as it is now
        placed->Render(ctx.get(), Rect2Df(0, 0, 160, 28));
        for (const auto& child : placed->GetChildren())
            if (std::dynamic_pointer_cast<UltraCanvasTextInput>(child)) return child->GetBounds();
        return Rect2Df();
    };
    Check(textArea().x == margin && textArea().Right() == line, "a left-to-right hint has the whole width");
    placed->SetPlaceholder("اختيار تاريخ");
    Check(textArea().x == margin && textArea().Right() == line - margin, "an Arabic hint keeps the margin from the line");
    placed->SetPlaceholder("בחירת תאריך");
    Check(textArea().Right() == line - margin, "a Hebrew hint too");
    placed->SetSelectedDate(UCDate(2026, 12, 24));
    Check(textArea().Right() == line, "a date has the whole width under such a hint");
    placed->Clear();
    Check(textArea().Right() == line - margin, "... and the hint its margin again");
    placed.reset();

    view.reset();
    own.reset();
    picker.reset();
    hinted.reset();
    german.reset();
    UltraLocalisation::SetLanguage("de");   // no handler left behind: nothing to crash on
    Check(true, "destroyed views and pickers leave no handler");

    UltraLocalisation::Reset();
    fs::remove_all(root, ec);
    std::printf("DatePickerLanguageTest: %d checks, %d failed\n", testCount, failCount);
    return failCount == 0 ? 0 : 1;
}

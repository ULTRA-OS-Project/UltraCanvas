// Tests/UltraMail/test_datetext.cpp
// The dates of the message list and the reading pane, in the formats of the
// reader's region.
#include "test_framework.h"
#include "UltraMailDateText.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <ctime>
#include <string>

using namespace UltraMail;
using UltraCanvas::UltraLocalisation;

namespace {

int64_t Local(int year, int month, int day, int hour, int minute) {
    std::tm tm{};
    tm.tm_year = year - 1900;
    tm.tm_mon = month - 1;
    tm.tm_mday = day;
    tm.tm_hour = hour;
    tm.tm_min = minute;
    tm.tm_isdst = -1;
    return static_cast<int64_t>(std::mktime(&tm));
}

// The formats of `language` for as long as it lives.
struct Formats {
    explicit Formats(const char* language) {
        UltraLocalisation::OverrideSystemFormats(UltraLocalisation::LanguageFormats(language));
    }
    ~Formats() { UltraLocalisation::OverrideSystemFormats(std::nullopt); }
};

} // namespace

TEST(datetext_day_and_month_of_a_date_pattern) {
    REQUIRE_EQ(DayMonthPattern("MMM d, yyyy"), std::string("MMM d"));
    REQUIRE_EQ(DayMonthPattern("dd.MM.yyyy"), std::string("dd.MM."));
    REQUIRE_EQ(DayMonthPattern("d. M. yyyy"), std::string("d. M."));
    REQUIRE_EQ(DayMonthPattern("d MMM yyyy"), std::string("d MMM"));
    REQUIRE_EQ(DayMonthPattern("d MMM, yyyy"), std::string("d MMM"));
    REQUIRE_EQ(DayMonthPattern("dd/MM/yyyy"), std::string("dd/MM"));
    REQUIRE_EQ(DayMonthPattern("d 'de' MMM 'de' yyyy"), std::string("d 'de' MMM"));
    REQUIRE_EQ(DayMonthPattern("d MMM yyyy '\xD0\xB3.'"), std::string("d MMM"));                    // 'г.'
    REQUIRE_EQ(DayMonthPattern("yyyy-MM-dd"), std::string("MM-dd"));
    REQUIRE_EQ(DayMonthPattern("yyyy. MMM d."), std::string("MMM d."));
    REQUIRE_EQ(DayMonthPattern("yyyy\xE5\xB9\xB4M\xE6\x9C\x88""d\xE6\x97\xA5"),                     // 年 月 日
               std::string("M\xE6\x9C\x88""d\xE6\x97\xA5"));
    REQUIRE_EQ(DayMonthPattern("dd\xE2\x80\x8F/MM\xE2\x80\x8F/yyyy"), std::string("dd\xE2\x80\x8F/MM"));
    REQUIRE_EQ(DayMonthPattern("MMM d"), std::string("MMM d"));
    REQUIRE_EQ(DayMonthPattern("MM/yyyy"), std::string("MM/yyyy"));
    REQUIRE(DayMonthPattern("").empty());
}

TEST(datetext_the_list_says_time_day_or_date) {
    const std::time_t now = static_cast<std::time_t>(Local(2026, 12, 28, 18, 0));
    {
        Formats german("de");
        REQUIRE_EQ(FormatListDate(Local(2026, 12, 28, 14, 2), now), std::string("14:02"));
        REQUIRE_EQ(FormatListDate(Local(2026, 1, 14, 14, 2), now), std::string("14.01."));
        REQUIRE_EQ(FormatListDate(Local(2025, 1, 14, 14, 2), now), std::string("14.01.2025"));
        REQUIRE_EQ(FormatShortDate(Local(2025, 1, 14, 14, 2)), std::string("14.01.2025 14:02"));
    }
    {
        Formats english("en");
        REQUIRE_EQ(FormatListDate(Local(2026, 1, 14, 14, 2), now), std::string("Jan 14"));
        REQUIRE_EQ(FormatListDate(Local(2025, 1, 14, 14, 2), now), std::string("Jan 14, 2025"));
    }
    REQUIRE(FormatListDate(0, now).empty());
    REQUIRE(FormatShortDate(0).empty());
}

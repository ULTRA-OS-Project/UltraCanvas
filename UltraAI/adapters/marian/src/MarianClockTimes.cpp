// UltraAI/adapters/marian/src/MarianClockTimes.cpp
// Version: 0.3.0 - Japanese and Chinese; DropInventedDayHalf
// Version: 0.2.0 - 21 more languages, from MarianClockPhrases; "at 8" is "at 8:00"
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "MarianClockTimes.h"

#include "MarianClockPhrases.h"
#include "MarianMessageText.h"
#include "MarianUnicode.h"

#include <algorithm>
#include <initializer_list>
#include <optional>
#include <vector>

namespace UltraAI::Marian {

namespace {

using Words = std::initializer_list<std::string_view>;

struct Word {
    std::string text;               // small letters, "ё" as "е"
    size_t begin = 0;
    size_t end = 0;
    int number = -1;                // of one or two digits, else -1
};

// Words `first` to `last`, to be written as `text`. `end` is past `last` when
// a full stop goes with it ("p.m.").
struct Found {
    size_t last = 0;
    std::string text;
    size_t end = 0;
};

// A time read from the message, in minutes since midnight.
struct Clock {
    size_t last = 0;
    int minutes = 0;
    bool hasMinutes = false;
};

void AppendLowered(std::string& out, char32_t c) {
    if ((c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) || (c >= 0x410 && c <= 0x42F)) c += 0x20;
    if (c == 0x401 || c == 0x451) c = 0x435;
    if (c < 0x80) {
        out += static_cast<char>(c);
    } else {                        // letters end at U+052F: two bytes
        out += static_cast<char>(0xC0 | (c >> 6));
        out += static_cast<char>(0x80 | (c & 0x3F));
    }
}

bool In(const std::string& word, Words list) {
    return std::find(list.begin(), list.end(), std::string_view(word)) != list.end();
}

// The place of `word` in `list`, counted from 1; 0 when it is not there.
int PlaceIn(const std::string& word, Words list) {
    const auto at = std::find(list.begin(), list.end(), std::string_view(word));
    return at == list.end() ? 0 : static_cast<int>(at - list.begin()) + 1;
}

std::string Written(int minutes) {
    const int rest = minutes % 60;
    return std::to_string(minutes / 60) + (rest < 10 ? ":0" : ":") + std::to_string(rest);
}

// `minutes` before (negative) or after the full hour `hour`. Before one is
// twelve something, on a clock that does not say which half of the day.
int Around(int hour, int minutes) {
    if (minutes >= 0) return hour * 60 + minutes;
    return (hour == 1 ? 12 : hour - 1) * 60 + 60 + minutes;
}

// Whether `gap` is nothing but spaces, the ones that keep a line together
// ("7 h 30", "7 p. m.") among them.
bool OnlySpaces(std::string_view gap) {
    while (!gap.empty()) {
        if (gap.front() == ' ' || gap.front() == '\t') gap.remove_prefix(1);
        else if (gap.substr(0, 2) == "\xC2\xA0") gap.remove_prefix(2);
        else if (gap.substr(0, 3) == "\xE2\x80\xAF") gap.remove_prefix(3);
        else return false;
    }
    return true;
}

class Reader {
public:
    explicit Reader(std::string_view text) : text_(text) {
        for (size_t at = 0, used = 0; at < text.size();) {
            char32_t c = DecodeUtf8(text, at, used);
            const bool digits = c != kInvalidCharacter && IsDigit(c);
            if (!digits && (c == kInvalidCharacter || !IsLetter(c))) { at += used; continue; }
            Word word;
            word.begin = at;
            while (at < text.size()) {
                c = DecodeUtf8(text, at, used);
                if (c == kInvalidCharacter || (digits ? !IsDigit(c) : !IsLetter(c))) break;
                AppendLowered(word.text, c);
                at += used;
            }
            word.end = at;
            if (digits && word.text.size() <= 2) word.number = std::stoi(word.text);
            words_.push_back(std::move(word));
        }
    }

    std::string_view Text() const { return text_; }
    size_t Count() const { return words_.size(); }
    const Word& At(size_t i) const { return words_[i]; }

    bool Is(size_t i, Words list) const { return i < Count() && In(words_[i].text, list); }

    // What stands between a word and the next.
    std::string_view Gap(size_t i) const {
        return text_.substr(words_[i].end, words_[i + 1].begin - words_[i].end);
    }

    // Whether the word after `i` belongs with it: spaces or a hyphen between.
    bool Joined(size_t i) const {
        if (i + 1 >= Count()) return false;
        const std::string_view gap = Gap(i);
        return gap == "-" || (!gap.empty() && OnlySpaces(gap));
    }

    // The same without the hyphen, and with nothing between: "7h30", "7 h 30".
    bool Spaced(size_t i) const { return i + 1 < Count() && OnlySpaces(Gap(i)); }

    bool NextIs(size_t i, Words list) const { return Joined(i) && Is(i + 1, list); }
    bool PreviousIs(size_t i, Words list) const { return i > 0 && Joined(i - 1) && Is(i - 1, list); }

    // Whether the number at `i` is a piece of a longer one, a date or a price.
    bool PieceOfNumber(size_t first, size_t last) const {
        const auto glued = [&](size_t i) {
            const std::string_view gap = Gap(i);
            return words_[i].text.front() <= '9' && words_[i + 1].text.front() <= '9' &&
                   (gap == "." || gap == "," || gap == ":" || gap == "/");
        };
        if (first > 0 && glued(first - 1)) return true;
        if (last + 1 < Count() && glued(last)) return true;
        size_t at = words_[last].end;
        while (at < text_.size() && text_[at] == ' ') ++at;
        const std::string_view rest = text_.substr(at);
        return rest.substr(0, 1) == "%" || rest.substr(0, 1) == "$" || rest.substr(0, 3) == "\xE2\x82\xAC";
    }

    // The word itself, as it was written.
    std::string Original(size_t i) const {
        return std::string(text_.substr(words_[i].begin, words_[i].end - words_[i].begin));
    }

    // "7", "7:45", "7.45", or an hour in words when `hours` names them.
    std::optional<Clock> ReadClock(size_t i, Words hours) const {
        if (i >= Count()) return std::nullopt;
        Clock clock;
        clock.last = i;
        int hour = words_[i].number;
        if (hour < 0) hour = PlaceIn(words_[i].text, hours);
        else if (i + 1 < Count() && (Gap(i) == ":" || Gap(i) == ".") && words_[i + 1].text.size() == 2 &&
                 words_[i + 1].number >= 0 && words_[i + 1].number < 60) {
            clock.hasMinutes = true;
            clock.minutes = words_[i + 1].number;
            clock.last = i + 1;
        } else if (hour == 0) {
            return std::nullopt;
        }
        if ((hour == 0 && !clock.hasMinutes) || hour > 24 || PieceOfNumber(i, clock.last)) return std::nullopt;
        clock.minutes += hour * 60;
        return clock;
    }

    // A hyphen or dash, or one of `list`, between a time that ends at `last`
    // and what may be another. The word that one starts with; 0 for none.
    size_t AfterRange(size_t last, Words list) const {
        if (last + 1 >= Count()) return 0;
        std::string_view gap = Gap(last);
        while (!gap.empty() && gap.front() == ' ') gap.remove_prefix(1);
        while (!gap.empty() && gap.back() == ' ') gap.remove_suffix(1);
        if (gap == "-" || gap == "\xE2\x80\x93") return last + 1;
        return NextIs(last, list) && Joined(last + 1) ? last + 2 : 0;
    }

    // Whether the sentence, or a part of it, ends after word `i`.
    bool EndsAfter(size_t i) const {
        size_t at = words_[i].end;
        while (at < text_.size() && text_[at] == ' ') ++at;
        if (at == text_.size()) return true;
        if (text_[at] == ',') return i + 1 == Count() || words_[i + 1].number < 0;
        return std::string_view(".!?)\r\n").find(text_[at]) != std::string_view::npos;
    }

private:
    std::string_view text_;
    std::vector<Word> words_;
};

// ===== GERMAN =====

constexpr Words kGermanNumbers = {"eins", "zwei", "drei", "vier", "fünf", "sechs", "sieben", "acht",
                                  "neun", "zehn", "elf", "zwölf"};

// What makes "fünf nach zehn Tagen" and "halb zwei Liter" no time.
bool GermanCounts(const Reader& r, size_t last) {
    return r.NextIs(last, {"tag", "tage", "tagen", "woche", "wochen", "stunde", "stunden", "minute", "minuten",
                           "sekunde", "sekunden", "monat", "monate", "monaten", "jahr", "jahre", "jahren", "leute",
                           "leuten", "mann", "person", "personen", "kinder", "kindern", "euro", "cent", "prozent",
                           "kilo", "kg", "gramm", "liter", "meter", "metern", "km", "kilometer", "kilometern",
                           "stück", "runde", "runden", "punkte", "punkten", "spielen"});
}

std::optional<Found> FindGerman(const Reader& r, size_t i) {
    // The hour at `at` with `minutes` around it, and an "Uhr" after it.
    const auto around = [&](size_t at, int minutes) -> std::optional<Found> {
        if (at >= r.Count()) return std::nullopt;
        const int hour = r.At(at).number >= 0 ? r.At(at).number : PlaceIn(r.At(at).text, kGermanNumbers);
        if (hour < 1 || hour > 24 || r.PieceOfNumber(at, at) || GermanCounts(r, at)) return std::nullopt;
        return Found{r.NextIs(at, {"uhr"}) ? at + 1 : at, Written(Around(hour, minutes))};
    };

    const bool joined = r.Joined(i);
    if (joined && r.Is(i, {"halb"})) return around(i + 1, -30);
    if (joined && r.Is(i, {"dreiviertel"})) return around(i + 1, -15);
    if (joined && r.Is(i, {"drei"}) && r.Is(i + 1, {"viertel"}) && r.Joined(i + 1)) return around(i + 2, -15);
    if (joined && r.Is(i, {"viertel"}) && !r.PreviousIs(i, {"ein"})) {
        if (r.Is(i + 1, {"vor", "nach"})) {
            return r.Joined(i + 1) ? around(i + 2, r.Is(i + 1, {"vor"}) ? -15 : 15) : std::nullopt;
        }
        return around(i + 1, -45);      // "viertel acht": a quarter of the eighth hour
    }

    // "fünf vor acht", "10 nach halb 7", "zwei Minuten vor eins"
    int minutes = r.At(i).number >= 0 ? r.At(i).number : PlaceIn(r.At(i).text, kGermanNumbers);
    if (r.Is(i, {"fünfzehn"})) minutes = 15;
    if (r.Is(i, {"zwanzig"})) minutes = 20;
    if (r.Is(i, {"fünfundzwanzig"})) minutes = 25;
    if (joined && minutes > 0 && minutes < 30 && !r.PieceOfNumber(i, i)) {
        const bool said = r.Is(i + 1, {"minuten", "minute", "min"});
        const size_t side = said ? i + 2 : i + 1;
        if ((said || minutes % 5 == 0) && r.Is(side, {"vor", "nach"}) && r.Joined(side) && r.Joined(side - 1)) {
            if (r.Is(side, {"vor"})) minutes = -minutes;
            const std::optional<Found> found = r.NextIs(side, {"halb"}) && r.Joined(side + 1)
                ? around(side + 2, minutes - 30) : around(side + 1, minutes);
            if (found) return found;
        }
    }

    if (r.Is(i, {"um"}) && r.NextIs(i, {"eins"}) && !r.NextIs(i + 1, {"reicher", "ärmer", "weiter", "höher", "größer", "kleiner"})) {
        return Found{i + 1, r.Original(i) + " 1:00"};
    }

    // "8 Uhr", "acht Uhr dreißig", "von 8 bis 10 Uhr". To the models "8 Uhr"
    // is in the morning, in "heute Abend um 8 Uhr" as well.
    std::optional<Clock> clock = r.ReadClock(i, kGermanNumbers);
    if (!clock && r.Is(i, {"ein"})) clock = Clock{i, 60, false};
    if (!clock) return std::nullopt;
    if (r.NextIs(clock->last, {"uhr"})) {
        if (clock->last + 2 < r.Count() && r.Gap(clock->last + 1) == "-") return std::nullopt;    // "2-Uhr-Position"
        size_t last = clock->last + 1;
        if (!clock->hasMinutes && r.Joined(last) && !GermanCounts(r, last + 1)) {
            const Word& next = r.At(last + 1);
            int past = next.text.size() == 2 && !r.PieceOfNumber(last + 1, last + 1) ? next.number : -1;
            if (const int tens = PlaceIn(next.text, {"zehn", "zwanzig", "dreißig", "vierzig", "fünfzig"})) past = tens * 10;
            if (r.Is(last + 1, {"dreissig"})) past = 30;
            if (r.Is(last + 1, {"fünfzehn"})) past = 15;
            if (r.Is(last + 1, {"fünfundvierzig"})) past = 45;
            // "um 8 Uhr zehn Brötchen": a noun after it has a capital.
            const bool counted = next.number < 0 && r.Joined(last + 1) &&
                                 !In(r.At(last + 2).text, {"uhr"}) &&
                                 !IsSmallLetter([&] { size_t used = 0; return DecodeUtf8(r.Text(), r.At(last + 2).begin, used); }());
            if (past >= 0 && past < 60 && !counted) return Found{last + 1, Written(clock->minutes + past)};
        }
        // The models know "19 Uhr" to be 7 p.m.
        if (!clock->hasMinutes && clock->minutes > 12 * 60) return std::nullopt;
        return Found{last, Written(clock->minutes)};
    }
    const bool between = r.PreviousIs(i, {"zwischen"});
    if (const size_t second = between ? r.AfterRange(clock->last, {"bis", "und"}) : r.AfterRange(clock->last, {"bis", "oder"})) {
        const std::optional<Clock> to = r.ReadClock(second, kGermanNumbers);
        if (to && r.NextIs(to->last, {"uhr"})) {
            const size_t from = r.At(clock->last).end;
            return Found{to->last + 1, Written(clock->minutes) +
                         std::string(r.Text().substr(from, r.At(second).begin - from)) + Written(to->minutes)};
        }
    }
    return std::nullopt;
}

// ===== ENGLISH =====

constexpr Words kEnglishNumbers = {"one", "two", "three", "four", "five", "six", "seven", "eight",
                                   "nine", "ten", "eleven", "twelve"};

// "a quarter to one of them", "ten past three people"
bool EnglishCounts(const Reader& r, size_t last) {
    return r.NextIs(last, {"of", "people", "person", "persons", "guys", "kids", "hour", "hours", "minute", "minutes",
                           "second", "seconds", "day", "days", "week", "weeks", "month", "months", "year", "years",
                           "times", "dollars", "bucks", "euros", "pounds", "percent", "miles", "kilos", "points"});
}

enum class HalfOfDay { NotSaid, Morning, Afternoon };

// The "am" or "p.m." after word `last`, which moves on to it. `end` is where
// it ends in the text: before its last full stop when that ends the sentence.
HalfOfDay ReadHalfOfDay(const Reader& r, size_t& last, size_t& end) {
    end = r.At(last).end;
    if (last + 1 >= r.Count() || !(r.Gap(last).empty() || r.Joined(last))) return HalfOfDay::NotSaid;
    const size_t at = last + 1;
    const bool pm = r.Is(at, {"pm", "p"});
    if (r.Is(at, {"am", "pm"})) {
        last = at;
    } else if (r.Is(at, {"a", "p"}) && r.Is(at + 1, {"m"}) && r.Gap(at) == ".") {
        last = at + 1;
    } else {
        return HalfOfDay::NotSaid;
    }
    end = r.At(last).end;
    const std::string_view text = r.Text();
    if (last == at + 1 && end < text.size() && text[end] == '.') {
        size_t next = end + 1;
        while (next < text.size() && text[next] == ' ') ++next;
        size_t used = 0;
        const char32_t c = DecodeUtf8(text, next, used);
        const bool day = last + 1 < r.Count() && r.At(last + 1).begin == next &&
            r.Is(last + 1, {"monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"});
        const bool goesOn = next < text.size() && c < 0x80 && c != '\n' && c != '\r' && !(c >= 'A' && c <= 'Z');
        if (goesOn || day) ++end;
    }
    return pm ? HalfOfDay::Afternoon : HalfOfDay::Morning;
}

int InHalf(int minutes, HalfOfDay half) {
    if (half == HalfOfDay::NotSaid || minutes >= 13 * 60) return minutes;
    return minutes % (12 * 60) + (half == HalfOfDay::Afternoon ? 12 * 60 : 0);
}

std::optional<Found> FindEnglish(const Reader& r, size_t i) {
    const auto around = [&](size_t at, int minutes) -> std::optional<Found> {
        if (at >= r.Count()) return std::nullopt;
        const int hour = r.At(at).number >= 0 ? r.At(at).number : PlaceIn(r.At(at).text, kEnglishNumbers);
        if (hour < 1 || hour > 24 || r.PieceOfNumber(at, at) || EnglishCounts(r, at)) return std::nullopt;
        Found found{at, {}};
        const HalfOfDay half = ReadHalfOfDay(r, found.last, found.end);
        found.text = Written(InHalf(Around(hour, minutes), half));
        return found;
    };
    const auto isTo = [&](size_t at) { return r.Is(at, {"to", "till", "til"}); };
    const auto isPast = [&](size_t at) { return r.Is(at, {"past", "after"}); };

    const bool joined = r.Joined(i);
    if (joined && r.Is(i, {"half"})) {
        if (r.Is(i + 1, {"past"})) return r.Joined(i + 1) ? around(i + 2, 30) : std::nullopt;
        // British: "at half seven" is half past.
        if (r.PreviousIs(i, {"at", "by", "around", "about", "until", "till", "before", "after", "since", "from"})) {
            return around(i + 1, 30);
        }
        return std::nullopt;
    }
    const size_t quarter = joined && r.Is(i, {"a"}) ? i + 1 : i;
    if (r.Is(quarter, {"quarter"}) && r.Joined(quarter) && r.Joined(quarter + 1)) {
        if (isPast(quarter + 1)) return around(quarter + 2, 15);
        if (isTo(quarter + 1)) return around(quarter + 2, -15);
        return std::nullopt;
    }

    // "ten past eight", "twenty-five to six", "3 minutes to 8"
    int minutes = r.At(i).number >= 0 ? r.At(i).number : PlaceIn(r.At(i).text, kEnglishNumbers);
    size_t last = i;
    if (r.Is(i, {"fifteen"})) minutes = 15;
    if (r.Is(i, {"twenty"})) {
        minutes = 20;
        if (r.NextIs(i, {"five"})) { minutes = 25; last = i + 1; }
    }
    if (minutes > 0 && minutes < 30 && r.Joined(last) && !r.PieceOfNumber(i, last)) {
        const bool said = r.Is(last + 1, {"minutes", "minute", "mins", "min"});
        const size_t side = said ? last + 2 : last + 1;
        // "five to six people" and "won ten to eight": only what is said of a
        // clock counts.
        const bool clock = r.PreviousIs(i, {"at", "is", "its", "was"}) ||
                           (i > 1 && r.Is(i - 1, {"s"}) && r.Is(i - 2, {"it"}) && r.Joined(i - 1));
        const bool surely = said || (r.Is(side, {"past"}) && minutes % 5 == 0) || (clock && minutes % 5 == 0);
        if (surely && (isTo(side) || isPast(side)) && r.Joined(side) && r.Joined(side - 1)) {
            if (const std::optional<Found> found = around(side + 1, isTo(side) ? -minutes : minutes)) return found;
        }
    }

    // "Meet me at one": the models take it for one of something. And "see you
    // at 8" is "at the age of 8" in Finnish and Hebrew.
    const int bare = r.Is(i, {"one"}) ? 1 : r.At(i).number;
    if (bare >= 1 && bare <= 24 && r.PreviousIs(i, {"at"}) && r.EndsAfter(i) && !r.PieceOfNumber(i, i) &&
        !(i > 1 && r.PreviousIs(i - 1, {"look", "looking", "looked"}))) return Found{i, Written(bare * 60)};

    // "7 pm", "7.30pm", and the first of "2 to 4 pm"
    const std::optional<Clock> time = r.ReadClock(i, kEnglishNumbers);
    if (!time) return std::nullopt;
    Found found{time->last, {}};
    HalfOfDay half = ReadHalfOfDay(r, found.last, found.end);
    if (half == HalfOfDay::NotSaid) {
        const bool between = r.PreviousIs(i, {"between"});
        const size_t second = between ? r.AfterRange(time->last, {"and"}) : r.AfterRange(time->last, {"to", "till", "until", "or"});
        const std::optional<Clock> to = second ? r.ReadClock(second, kEnglishNumbers) : std::nullopt;
        if (!to) return std::nullopt;
        size_t toLast = to->last, toEnd = 0;
        half = ReadHalfOfDay(r, toLast, toEnd);
        if (half == HalfOfDay::NotSaid) return std::nullopt;
        // "10 to 2 pm" starts in the morning.
        if (InHalf(time->minutes, half) >= InHalf(to->minutes, half)) {
            half = half == HalfOfDay::Morning ? HalfOfDay::Afternoon : HalfOfDay::Morning;
        }
    }
    found.text = Written(InHalf(time->minutes, half));
    return found;
}

// ===== RUSSIAN =====

constexpr Words kRussianHours = {"час", "два", "три", "четыре", "пять", "шесть", "семь", "восемь",
                                 "девять", "десять", "одиннадцать", "двенадцать"};
// "of the eighth": the hour that is running
constexpr Words kRussianRunningHours = {"первого", "второго", "третьего", "четвертого", "пятого", "шестого",
                                        "седьмого", "восьмого", "девятого", "десятого", "одиннадцатого",
                                        "двенадцатого"};
constexpr Words kRussianDays = {"сегодня", "завтра", "послезавтра", "понедельник", "вторник", "среду", "четверг",
                                "пятницу", "субботу", "воскресенье", "давай", "давайте", "встретимся",
                                "встречаемся", "увидимся", "приходи", "приходите", "приду", "приеду", "буду"};

// "the floor of the second storey", "half of the first period", "without five
// minutes a hundred roubles"
bool RussianCounts(const Reader& r, size_t last) {
    return r.NextIs(last, {"этажа", "тайма", "периода", "этапа", "месяца", "года", "тура", "курса", "класса", "сезона",
                           "раунда", "матча", "века", "тома", "круга", "ряда", "урока", "акта", "блока", "пункта",
                           "уровня", "сета", "подъезда", "полугодия", "квартала", "семестра", "фильма", "лет",
                           "год", "раз", "раза", "дней", "недели", "недель", "месяцев", "минут", "минуты",
                           "секунд", "человек", "человека", "рублей", "рубля", "руб", "тысяч", "тысячи",
                           "процентов", "км", "кг", "метров", "штук"});
}

std::optional<Found> FindRussian(const Reader& r, size_t i) {
    // The models take "1:30 дня" for the night.
    const auto found = [&](size_t last, int minutes) {
        if (r.NextIs(last, {"часов", "часа", "час"})) ++last;
        if (r.NextIs(last, {"дня"})) {
            ++last;
            if (minutes < 12 * 60) minutes += 12 * 60;
        }
        return Found{last, Written(minutes)};
    };
    // `minutes` into the running hour at `at`
    const auto running = [&](size_t at, int minutes) -> std::optional<Found> {
        const int hour = at < r.Count() ? PlaceIn(r.At(at).text, kRussianRunningHours) : 0;
        if (hour == 0 || RussianCounts(r, at)) return std::nullopt;
        return found(at, Around(hour, minutes - 60));
    };

    const std::string& word = r.At(i).text;
    constexpr std::string_view half = "пол";
    if (word.size() > half.size() && std::string_view(word).substr(0, half.size()) == half) {
        const int hour = PlaceIn(word.substr(half.size()), kRussianRunningHours);
        if (hour > 0 && !RussianCounts(r, i)) return found(i, Around(hour, -30));
    }
    const bool joined = r.Joined(i);
    // "съел половину второго пирога": a time has its preposition.
    if (joined && (r.Is(i, {"пол", "половина"}) || (r.Is(i, {"половине"}) && r.PreviousIs(i, {"в", "к"})) ||
                   (r.Is(i, {"половину"}) && r.PreviousIs(i, {"в", "на", "под"})) ||
                   (r.Is(i, {"половины"}) && r.PreviousIs(i, {"с", "до", "после", "около", "от"})))) {
        return running(i + 1, 30);
    }
    if (joined && r.Is(i, {"четверть", "четверти"})) return running(i + 1, 15);

    // "десять минут девятого"
    int minutes = r.At(i).number >= 0 ? r.At(i).number : PlaceIn(word, kRussianHours);
    size_t last = i;
    if (r.Is(i, {"пятнадцать"})) minutes = 15;
    if (r.Is(i, {"двадцать"})) {
        minutes = 20;
        if (r.NextIs(i, {"пять"})) { minutes = 25; last = i + 1; }
    }
    if (minutes > 0 && minutes < 60 && !r.PieceOfNumber(i, last) && r.NextIs(last, {"минут", "минуты"}) && r.Joined(last + 1)) {
        if (const std::optional<Found> time = running(last + 2, minutes)) return time;
    }

    // "без четверти восемь", "без двадцати пяти минут шесть", "без 10 8"
    if (joined && r.Is(i, {"без"})) {
        size_t at = i + 1;
        int before = r.At(at).number;
        if (r.Is(at, {"четверти", "пятнадцати"})) before = 15;
        if (r.Is(at, {"пяти"})) before = 5;
        if (r.Is(at, {"десяти"})) before = 10;
        if (r.Is(at, {"двадцати"})) {
            before = 20;
            if (r.NextIs(at, {"пяти"})) { before = 25; ++at; }
        }
        if (r.NextIs(at, {"минут"})) ++at;
        ++at;
        if (before < 1 || before > 30 || !r.Joined(at - 1) || at >= r.Count()) return std::nullopt;
        const int hour = r.At(at).number >= 0 ? r.At(at).number : PlaceIn(r.At(at).text, kRussianHours);
        if (hour < 1 || hour > 24 || r.PieceOfNumber(at, at) || RussianCounts(r, at)) return std::nullopt;
        return found(at, Around(hour, -before));
    }

    // "в 7" at the end of what is said is an hour, and so is "завтра в час",
    // but not "100 км в час". Nobody says "в 1" for one o'clock.
    if (joined && r.Is(i, {"в", "к"})) {
        const std::string preposition = r.Original(i);
        const std::optional<Clock> clock = r.ReadClock(i + 1, {});
        if (clock && !clock->hasMinutes && clock->minutes > 60 && r.EndsAfter(clock->last)) return Found{clock->last, preposition + " " + Written(clock->minutes)};
        if (r.Is(i + 1, {"час"}) && r.PreviousIs(i, kRussianDays) && !r.NextIs(i + 1, {"пик", "дня", "ночи"})) {
            return Found{i + 1, preposition + " 1:00"};
        }
    }
    const std::optional<Clock> clock = r.ReadClock(i, {});
    if (clock && clock->hasMinutes && r.NextIs(clock->last, {"дня"})) return found(clock->last, clock->minutes);
    return std::nullopt;
}

// ===== SPANISH, PORTUGUESE, FRENCH =====

struct NamedMinutes {
    std::string_view word;
    int minutes;
};

// The minutes at word `at`: a name, two digits, or a name and a five ("vinte e
// cinco"), whose words are `five`. 0 when it is none; `last` moves to the end.
int ReadMinutes(const Reader& r, size_t at, size_t& last, std::initializer_list<NamedMinutes> names, Words five) {
    if (at >= r.Count()) return 0;
    last = at;
    const Word& word = r.At(at);
    if (word.number > 0) return word.number < 60 && word.text.size() == 2 && !r.PieceOfNumber(at, at) ? word.number : 0;
    for (const NamedMinutes& name : names) {
        if (word.text != name.word) continue;
        size_t next = at;
        const bool tens = name.minutes >= 20 && name.minutes % 10 == 0 && !In(word.text, {"media", "meia", "demie", "demi"});
        const bool more = tens && std::all_of(five.begin(), five.end(), [&](std::string_view w) {
            return r.Joined(next) && r.Is(++next, {w});
        });
        if (more) last = next;
        return name.minutes + (more ? 5 : 0);
    }
    return 0;
}

// Hour and minutes of a twelve-hour clock in the afternoon or, `night`, the
// evening. One at night stays one.
int InAfternoon(int minutes, bool night) {
    const int hour = minutes / 60;
    if (hour > 12 || hour == 0) return minutes;
    if (hour == 12) return night ? minutes - 12 * 60 : minutes;
    return night && hour < 5 ? minutes : minutes + 12 * 60;
}

// The hour at word `at`, 1 to 24; 0 for none.
int HourAt(const Reader& r, size_t at, Words hours) {
    if (at >= r.Count() || r.PieceOfNumber(at, at)) return 0;
    const int hour = r.At(at).number >= 0 ? r.At(at).number : PlaceIn(r.At(at).text, hours);
    return hour <= 24 ? hour : 0;
}

constexpr Words kSpanishNumbers = {"una", "dos", "tres", "cuatro", "cinco", "seis", "siete", "ocho",
                                   "nueve", "diez", "once", "doce"};
constexpr std::initializer_list<NamedMinutes> kSpanishMinutes = {
    {"media", 30}, {"cuarto", 15}, {"cinco", 5}, {"diez", 10}, {"quince", 15}, {"veinte", 20},
    {"veinticinco", 25}, {"treinta", 30}, {"cuarenta", 40}, {"cincuenta", 50}};

bool SpanishCounts(const Reader& r, size_t last) {
    return r.NextIs(last, {"persona", "personas", "hora", "horas", "minuto", "minutos", "segundos", "día", "días",
                           "dia", "dias", "semana", "semanas", "mes", "meses", "año", "años", "euros", "pesos",
                           "dólares", "kilos", "kg", "km", "metros", "litros", "veces", "puntos", "chicos",
                           "chicas", "niños", "niñas", "amigos", "amigas"});
}

std::optional<Found> FindSpanish(const Reader& r, size_t i) {
    // "de la tarde", "de la noche" after word `last`: 1, 2, or 0 for neither.
    const auto dayPart = [&](size_t last) {
        if (!r.NextIs(last, {"de", "por", "en"}) || !r.NextIs(last + 1, {"la"})) return 0;
        return r.NextIs(last + 2, {"tarde"}) ? 1 : r.NextIs(last + 2, {"noche"}) ? 2 : 0;
    };
    // The models take "7:30 de la noche" for the morning.
    const auto found = [&](size_t last, int minutes) {
        const int part = dayPart(last);
        return part == 0 ? Found{last, Written(minutes)} : Found{last + 3, Written(InAfternoon(minutes, part == 2))};
    };
    size_t last = i;

    // Latin America: "diez para las ocho", "faltan diez para las ocho"
    const bool missing = r.Is(i, {"falta", "faltan"}) && r.Joined(i);
    size_t at = missing ? i + 1 : i;
    if (r.Is(at, {"un"}) && r.Joined(at)) ++at;
    int minutes = ReadMinutes(r, at, last, kSpanishMinutes, {"y", "cinco"});
    if (minutes == 0 && at < r.Count() && r.At(at).number > 0 && !r.PieceOfNumber(at, at)) { minutes = r.At(at).number; last = at; }
    if (minutes > 0 && minutes < 30 && !r.PreviousIs(i, {"para", "y", "menos"})) {
        if (r.NextIs(last, {"minutos"})) ++last;
        if (r.NextIs(last, {"para"}) && r.NextIs(last + 1, {"las", "la"}) && r.Joined(last + 2)) {
            const int hour = HourAt(r, last + 3, kSpanishNumbers);
            if (hour > 0 && !SpanishCounts(r, last + 3)) {
                Found result = found(last + 3, Around(hour, -minutes));
                const bool ready = i == 0 || !r.Joined(i - 1) ||
                    r.PreviousIs(i, {"a", "son", "es", "eran", "era", "ya", "de", "desde", "hasta", "sobre", "hacia", "tipo"});
                result.text.insert(0, missing ? (r.Original(i).front() == 'F' ? "Son las " : "son las ") : r.PreviousIs(i, {"las", "la"}) ? "" : ready ? "las " : "a las ");
                return result;
            }
        }
    }

    const std::optional<Clock> clock = r.ReadClock(i, kSpanishNumbers);
    if (!clock) return std::nullopt;
    const bool article = r.PreviousIs(i, {"las", "la", "tipo"});
    const bool digits = r.At(i).number >= 0;

    // "las siete y media", "las ocho menos cuarto"; not "entre las dos y cinco"
    // nor "siete y media" of anything.
    if (!clock->hasMinutes && r.NextIs(i, {"y", "menos"}) && r.Joined(i + 1)) {
        const size_t side = i + 1;
        const bool named = r.Is(side + 1, {"media", "cuarto"}) || r.Is(side + 2, {"cuarto"});
        minutes = ReadMinutes(r, r.Is(side + 1, {"un"}) && r.Joined(side + 1) ? side + 2 : side + 1, last,
                              kSpanishMinutes, {"y", "cinco"});
        const bool between = article && i > 1 && r.PreviousIs(i - 1, {"entre"}) && !named;
        if (minutes > 0 && !between && !SpanishCounts(r, last) && (article || (digits && named) || dayPart(last) != 0)) {
            return found(last, Around(clock->minutes / 60, r.Is(side, {"menos"}) ? -minutes : minutes));
        }
    }

    // "19.30 h", "a las 19h", "las 7.30", "7:30 de la noche"
    const bool mark = r.Spaced(clock->last) && r.Is(clock->last + 1, {"h", "hs", "hrs"});
    const bool hours = r.NextIs(clock->last, {"horas"});
    if (clock->hasMinutes) {
        const bool dot = r.Gap(i) == ".";
        if (mark || hours || (dot && article) || dayPart(clock->last) != 0) {
            return found(clock->last + (mark || hours ? 1 : 0), clock->minutes);
        }
        return std::nullopt;
    }
    if (article && clock->minutes < 24 * 60 && digits && (mark || (hours && clock->minutes > 12 * 60))) {
        return found(clock->last + 1, clock->minutes);
    }
    if (digits && !article) {
        if (const size_t second = r.AfterRange(i, {"a"})) {             // "de 9 a 17 h"
            const std::optional<Clock> to = r.ReadClock(second, {});
            if (to && to->minutes >= 8 * 60 && r.Spaced(to->last) && r.Is(to->last + 1, {"h", "hs", "hrs"})) {
                return Found{to->last + 1, Written(clock->minutes) +
                             std::string(r.Text().substr(r.At(i).end, r.At(second).begin - r.At(i).end)) + Written(to->minutes)};
            }
        }
    }
    const bool atHour = article && i > 1 && r.PreviousIs(i - 1, {"a"});
    if (atHour && ((digits && r.EndsAfter(i)) || (r.Is(i, {"una"}) && (r.EndsAfter(i) || dayPart(i) != 0)))) {
        return found(i, clock->minutes);
    }
    return std::nullopt;
}

constexpr Words kPortugueseNumbers = {"uma", "duas", "três", "quatro", "cinco", "seis", "sete", "oito",
                                      "nove", "dez", "onze", "doze"};
constexpr std::initializer_list<NamedMinutes> kPortugueseMinutes = {
    {"meia", 30}, {"quarto", 15}, {"cinco", 5}, {"dez", 10}, {"quinze", 15}, {"vinte", 20},
    {"trinta", 30}, {"quarenta", 40}, {"cinquenta", 50}};

bool PortugueseCounts(const Reader& r, size_t last) {
    return r.NextIs(last, {"pessoa", "pessoas", "hora", "horas", "minuto", "minutos", "segundos", "dia", "dias",
                           "semana", "semanas", "mês", "meses", "ano", "anos", "euros", "reais", "dólares",
                           "quilos", "kg", "km", "metros", "litros", "vezes", "pontos", "meninas", "meninos",
                           "crianças", "amigos", "amigas"});
}

std::optional<Found> FindPortuguese(const Reader& r, size_t i) {
    const auto dayPart = [&](size_t last) {
        if (!r.NextIs(last, {"da", "de"})) return 0;
        return r.NextIs(last + 1, {"tarde"}) ? 1 : r.NextIs(last + 1, {"noite"}) ? 2 : 0;
    };
    const auto found = [&](size_t last, int minutes) {
        const int part = dayPart(last);
        return part == 0 ? Found{last, Written(minutes)} : Found{last + 2, Written(InAfternoon(minutes, part == 2))};
    };
    const auto hourAt = [&](size_t at) { return r.Is(at, {"tres"}) ? 3 : HourAt(r, at, kPortugueseNumbers); };
    size_t last = i;

    // "ao meio-dia e meia", "meia-noite e dez"
    size_t at = r.Is(i, {"ao", "à"}) && r.Joined(i) ? i + 1 : i;
    const bool noon = r.Is(at, {"meio"}) && r.NextIs(at, {"dia"});
    if ((noon || (r.Is(at, {"meia"}) && r.NextIs(at, {"noite"}))) && r.NextIs(at + 1, {"e"}) && r.Joined(at + 2)) {
        const int past = ReadMinutes(r, at + 3, last, kPortugueseMinutes, {"e", "cinco"});
        if (past > 0 && !PortugueseCounts(r, last)) return Found{last, (at > i ? "às " : "") + Written((noon ? 12 * 60 : 0) + past)};
    }

    // Brazil: "quinze para as oito", "faltam dez para as oito"
    const bool missing = r.Is(i, {"falta", "faltam"}) && r.Joined(i);
    at = missing ? i + 1 : i;
    if (r.Is(at, {"um"}) && r.Joined(at)) ++at;
    int minutes = ReadMinutes(r, at, last, kPortugueseMinutes, {"e", "cinco"});
    if (minutes == 0 && at < r.Count() && r.At(at).number > 0 && !r.PieceOfNumber(at, at)) { minutes = r.At(at).number; last = at; }
    if (minutes > 0 && minutes < 30 && !r.PreviousIs(i, {"para", "pra", "e", "menos"})) {
        if (r.NextIs(last, {"minutos"})) ++last;
        if (r.NextIs(last, {"para", "pra", "pras"})) {
            const size_t hourWord = r.NextIs(last + 1, {"as", "às", "a", "à"}) ? last + 3 : last + 2;
            const int hour = r.Joined(hourWord - 1) && (hourWord == last + 3 || r.Is(last + 1, {"pras"})) ? hourAt(hourWord) : 0;
            if (hour > 0 && !PortugueseCounts(r, hourWord)) {
                Found result = found(hourWord, Around(hour, -minutes));
                const bool ready = i == 0 || !r.Joined(i - 1) ||
                    r.PreviousIs(i, {"às", "as", "ás", "são", "sao", "eram", "já", "ja", "umas", "até", "ate", "pelas", "das", "é"});
                result.text.insert(0, missing ? (r.Original(i).front() == 'F' ? "São " : "são ") : ready ? "" : "às ");
                return result;
            }
        }
    }

    const std::optional<Clock> clock = r.ReadClock(i, {});
    if (clock && clock->hasMinutes) {
        const bool dot = r.Gap(i) == "." && r.PreviousIs(i, {"às", "as", "das", "pelas"});
        return dayPart(clock->last) != 0 || dot ? std::optional(found(clock->last, clock->minutes)) : std::nullopt;
    }
    const int hour = hourAt(i);
    if (hour == 0) return std::nullopt;
    const bool article = r.PreviousIs(i, {"às", "as", "ás", "à", "das", "da", "pelas", "umas", "são", "sao", "eram", "é",
                                          "até", "ate"}) || (r.Is(i, {"uma"}) && r.PreviousIs(i, {"a"}));
    const bool digits = r.At(i).number >= 0;

    // "às sete e meia", "às oito menos um quarto"
    if (r.NextIs(i, {"e", "menos"}) && r.Joined(i + 1)) {
        const size_t side = i + 1;
        const bool named = r.Is(side + 1, {"meia", "quarto"}) || r.Is(side + 2, {"quarto"});
        minutes = ReadMinutes(r, r.Is(side + 1, {"um"}) && r.Joined(side + 1) ? side + 2 : side + 1, last,
                              kPortugueseMinutes, {"e", "cinco"});
        const bool between = i > 1 && r.Is(i - 2, {"entre"}) && article && !named;
        if (minutes > 0 && !between && !PortugueseCounts(r, last) && (article || (digits && named) || dayPart(last) != 0)) {
            return found(last, Around(hour, r.Is(side, {"menos"}) ? -minutes : minutes));
        }
    }

    // "19h30", "às 7h da noite"; not "demorei 2h30"
    if (digits && r.Spaced(i) && r.Is(i + 1, {"h", "hs", "hrs"})) {
        const bool spaced = r.Spaced(i + 1);
        minutes = spaced ? ReadMinutes(r, i + 2, last, {}, {}) : 0;
        if (spaced && r.Is(i + 2, {"00"})) { last = i + 2; }
        const bool hasMinutes = minutes > 0 || (spaced && r.Is(i + 2, {"00"}));
        if (hasMinutes && !PortugueseCounts(r, last) && (article || hour > 12 || dayPart(last) != 0)) {
            return found(last, hour * 60 + minutes);
        }
        if (!hasMinutes && article && hour <= 12) return found(i + 1, hour * 60);
        return std::nullopt;
    }
    if (r.Is(i, {"uma"}) && r.PreviousIs(i, {"à"})) return found(i, 60);
    return std::nullopt;
}

constexpr Words kFrenchNumbers = {"une", "deux", "trois", "quatre", "cinq", "six", "sept", "huit", "neuf", "dix",
                                  "onze", "douze", "treize", "quatorze", "quinze", "seize"};
constexpr std::initializer_list<NamedMinutes> kFrenchMinutes = {
    {"cinq", 5}, {"dix", 10}, {"quinze", 15}, {"vingt", 20}, {"trente", 30}, {"quarante", 40}, {"cinquante", 50}};

bool FrenchCounts(const Reader& r, size_t last) {
    return r.NextIs(last, {"personne", "personnes", "heure", "heures", "minute", "minutes", "secondes", "jour", "jours",
                           "semaine", "semaines", "mois", "an", "ans", "année", "années", "euros", "kilos", "kg",
                           "km", "mètres", "litres", "fois", "points", "enfants", "amis", "copains"});
}

std::optional<Found> FindFrench(const Reader& r, size_t i) {
    // "de l'après-midi", "du soir"
    const auto dayPart = [&](size_t last, size_t& end) {
        end = last + 2;
        if (r.NextIs(last, {"du"}) && r.NextIs(last + 1, {"soir"})) return 2;
        end = last + 4;
        const bool afternoon = r.NextIs(last, {"de"}) && r.NextIs(last + 1, {"l"}) && r.Is(last + 3, {"après", "apres"}) &&
                               r.NextIs(last + 3, {"midi"});
        return afternoon ? 1 : 0;
    };
    const auto found = [&](size_t last, int minutes) {
        size_t end = 0;
        const int part = dayPart(last, end);
        return part == 0 ? Found{last, Written(minutes)} : Found{end, Written(InAfternoon(minutes, part == 2))};
    };
    // What comes after an hour: "et demie", "moins le quart", "moins dix",
    // "vingt-cinq", "30". No minutes: 0, and `last` stays.
    enum class Side { NotSaid, Before, After };
    int minutes = 0;
    size_t last = i;
    const auto readSide = [&](size_t hourEnd) {
        last = hourEnd;
        if (!r.Spaced(hourEnd)) return Side::NotSaid;
        size_t at = hourEnd + 1;
        const bool less = r.Is(at, {"moins"}) && r.Joined(at);
        const bool plus = r.Is(at, {"et"}) && r.Joined(at);
        if (less || plus) ++at;
        if (less && r.Is(at, {"le", "un"}) && r.Joined(at)) ++at;
        if ((less || plus) && r.Is(at, {"quart"})) { minutes = 15; last = at; }
        else if (plus && r.Is(at, {"demie", "demi"})) { minutes = 30; last = at; }
        else if (!plus && at < r.Count()) {
            size_t end = at;
            minutes = ReadMinutes(r, at, end, kFrenchMinutes, {"cinq"});
            if (less && minutes == 0 && r.At(at).number > 0 && !r.PieceOfNumber(at, at)) minutes = r.At(at).number;
            if (r.Is(at, {"00"})) { last = end; return Side::After; }
            if (minutes > 0) last = end;
        }
        if (minutes == 0 || FrenchCounts(r, last)) { minutes = 0; last = hourEnd; return Side::NotSaid; }
        return less ? Side::Before : Side::After;
    };

    if (r.Is(i, {"midi", "minuit"})) {
        const int base = r.Is(i, {"midi"}) ? 12 * 60 : 0;
        // "après-midi et quinze personnes" is no time.
        const bool plain = r.NextIs(i, {"et", "moins"}) && !(i > 0 && r.Is(i - 1, {"après", "apres"}));
        const Side side = plain ? readSide(i) : Side::NotSaid;
        if (side == Side::NotSaid) return std::nullopt;
        return Found{last, Written(side == Side::After ? base + minutes : (base == 0 ? 24 * 60 : base) - minutes)};
    }

    size_t partEnd = 0;
    if (const std::optional<Clock> clock = r.ReadClock(i, {}); clock && clock->hasMinutes) {
        return dayPart(clock->last, partEnd) != 0 ? std::optional(found(clock->last, clock->minutes)) : std::nullopt;
    }

    // "19", "sept", "dix-neuf", "vingt et une", "vingt-deux"
    size_t hourEnd = i;
    int hour = r.At(i).number >= 0 ? HourAt(r, i, {}) : PlaceIn(r.At(i).text, kFrenchNumbers);
    if (r.Is(i, {"dix"}) && r.NextIs(i, {"sept", "huit", "neuf"})) hour = 10 + PlaceIn(r.At(++hourEnd).text, kFrenchNumbers);
    if (r.Is(i, {"vingt"})) {
        hour = 20;
        if (r.NextIs(i, {"deux", "trois"})) hour = 20 + PlaceIn(r.At(++hourEnd).text, kFrenchNumbers);
        else if (r.NextIs(i, {"et"}) && r.NextIs(i + 1, {"une"})) { hour = 21; hourEnd = i + 2; }
    }
    const bool midnight = r.Is(i, {"0", "00"});
    if ((hour == 0 && !midnight) || r.PreviousIs(i, {"vingt", "dix", "et"})) {
        if (hour == 0 || !r.PreviousIs(i, {"et"})) return std::nullopt;     // "entre 14h et 16h30"
    }

    const size_t mark = hourEnd + 1;
    if (!r.Spaced(hourEnd) || !r.Is(mark, {"h", "heure", "heures"})) return std::nullopt;
    const Side side = readSide(mark);

    // "deux heures et demie" and "2h30" are as often how long as when.
    const bool to = r.NextIs(last, {"à"}) && last + 2 < r.Count() && r.Joined(last + 1) &&
                    (r.At(last + 2).number >= 0 || In(r.At(last + 2).text, kFrenchNumbers) || r.Is(last + 2, {"midi", "minuit"}));
    const bool said = dayPart(last, partEnd) != 0 || (r.NextIs(last, {"du"}) && r.NextIs(last + 1, {"matin"}));
    const bool distance = r.NextIs(last, {"de", "d"}) && !said;                  // "à 2h30 de Paris"
    const bool range = r.PreviousIs(i, {"de", "entre", "et"}) && (to || r.PreviousIs(i, {"entre", "et"}));
    const bool when = said || (!distance && (range || r.PreviousIs(i, {"à", "a", "vers", "dès", "avant", "est", "déjà", "demain",
        "hier", "matin", "soir", "midi", "rdv", "aujourd", "hui", "lundi", "mardi", "mercredi", "jeudi", "vendredi",
        "samedi", "dimanche"})));
    const bool digits = r.At(i).number >= 0;
    if (side == Side::Before) return found(last, Around(hour, -minutes));
    if (side == Side::After) {
        const bool lasts = distance || (i > 0 && r.Is(i - 1, {"dure", "durée", "duré", "durer", "prend", "pris", "prendre", "pendant", "de",
            "pour", "depuis", "fait", "faut", "fallu", "reste", "mis", "met", "encore", "environ", "en", "plus", "moins",
            "attendu", "dormi", "après", "sur"}) && !range);
        if (when || hour > 12 || (digits && r.Is(mark, {"h"}) && !lasts)) return found(last, hour * 60 + minutes);
        return std::nullopt;
    }
    // "ce soir à 8h" is in the evening, and to the models "8h" is not.
    if (when && hour <= 12 && ((digits && r.Is(mark, {"h"})) || (r.Is(i, {"une"}) && (r.EndsAfter(mark) || said)))) {
        return found(mark, hour * 60);
    }
    return std::nullopt;
}

using Find = std::optional<Found> (*)(const Reader&, size_t);

// "Ich bin viertel acht da" and "буду дома без пяти шесть" need no "at"; with
// digits they do, or the model reads "I'm 7:15".
std::string_view MissingAt(const Reader& r, size_t i, Find find) {
    if (r.At(i).number >= 0 && r.Is(i + 1, {"uhr"})) return {};
    if (find == FindGerman && r.PreviousIs(i, {"bin", "bist", "sind", "komme", "kommst", "kommt", "kommen", "fahre",
                                               "fährt", "fahren", "beginnt", "treffen", "essen"})) return "um ";
    if (find == FindRussian && r.Is(i, {"без"}) && i > 0 && r.Joined(i - 1) &&
        !r.PreviousIs(i, {"в", "к", "до", "с", "на", "уже", "сейчас", "было", "почти", "время", "часах"})) return "в ";
    return {};
}

std::string Rewrite(std::string_view text, Find find) {
    const Reader reader(text);
    std::string result;
    size_t copied = 0;
    for (size_t i = 0; i < reader.Count(); ++i) {
        const std::optional<Found> found = find(reader, i);
        if (!found) continue;
        result += text.substr(copied, reader.At(i).begin - copied);
        result += MissingAt(reader, i, find);
        result += found->text;
        copied = std::max(found->end, reader.At(found->last).end);
        i = found->last;
    }
    result += text.substr(copied);
    return result;
}

} // namespace

std::string WriteClockTimes(std::string_view text, const std::string& language) {
    const Find find = language == "de" ? FindGerman : language == "en" ? FindEnglish
                    : language == "ru" ? FindRussian : language == "es" ? FindSpanish
                    : language == "pt" ? FindPortuguese : language == "fr" ? FindFrench : nullptr;
    std::string result;
    for (const MessagePart& part : SplitProtected(text)) {
        if (!part.translate) result += part.text;
        else result += find ? Rewrite(part.text, find) : WriteClockPhrases(part.text, language);
    }
    return result;
}

std::string DropInventedDayHalf(std::string_view english, std::string_view sentence) {
    bool said = false;
    for (const std::string_view word : {"午", "朝", "早", "晨", "昼", "夕", "晚", "晩", "夜", "AM", "PM", "am", "pm", "a.m", "p.m"})
        said = said || sentence.find(word) != std::string_view::npos;
    const auto digit = [&](size_t i) { return i < english.size() && IsDigit(static_cast<unsigned char>(english[i])); };
    std::string result;
    for (size_t i = 0; i < english.size();) {
        if (!digit(i)) { result += english[i++]; continue; }
        // "7", "19:00": the hour, and its minutes.
        size_t end = i;
        while (digit(end)) ++end;
        const int hour = end - i <= 2 ? std::stoi(std::string(english.substr(i, end - i))) : 25;
        if (end + 2 < english.size() && english[end] == ':' && digit(end + 1) && digit(end + 2)) end += 3;
        result += english.substr(i, end - i);
        i = end;
        if (hour > 24 || (said && hour <= 12)) continue;
        if (end < english.size() && english[end] == ' ') ++end;
        size_t next = 0;
        for (const std::string_view half : {"a.m.", "p.m.", "am", "pm"})
            if (next == 0 && english.substr(end, half.size()) == half) next = end + half.size();
        size_t used = 0;
        const char32_t after = next < english.size() ? DecodeUtf8(english, next, used) : U' ';
        if (next == 0 || (after != kInvalidCharacter && IsLetter(after)) || digit(next)) continue;
        i = next;
        // The stop of "p.m." was the sentence's own.
        if (i == english.size() && english[i - 1] == '.') result += '.';
    }
    return result;
}

std::string DropInventedEvening(std::string_view chinese, std::string_view sentence) {
    std::string folded(sentence);
    for (char& c : folded) if (c >= 'A' && c <= 'Z') c += 32;
    for (const std::string_view word : {"morning", "noon", "evening", "night", "dinner", "supper", "breakfast", " am", " pm", "a.m", "p.m"})
        if (folded.find(word) != std::string::npos) return std::string(chinese);
    // "19:30" is in the evening.
    for (size_t i = 0; i + 2 < folded.size(); ++i) {
        const auto digit = [&](size_t at) { return IsDigit(static_cast<unsigned char>(folded[at])); };
        if (digit(i) && digit(i + 1) && folded[i + 2] == ':' && (folded[i] == '2' || (folded[i] == '1' && folded[i + 1] > '2'))) return std::string(chinese);
    }
    std::string result;
    for (size_t i = 0; i < chinese.size();) {
        size_t skip = 0;
        for (const std::string_view half : {"晚上", "早上", "上午", "下午", "凌晨", "傍晚"}) {
            if (chinese.substr(i, half.size()) != half) continue;
            // An hour is next.
            size_t used = 0;
            const char32_t after = i + half.size() < chinese.size() ? DecodeUtf8(chinese, i + half.size(), used) : U' ';
            if (IsDigit(after) || std::u32string_view(U"一二三四五六七八九十两兩").find(after) != std::u32string_view::npos) skip = half.size();
        }
        if (skip == 0) result += chinese[i++];
        i += skip;
    }
    return result;
}

} // namespace UltraAI::Marian

// UltraAI/adapters/marian/src/MarianClockTimes.cpp
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module

#include "MarianClockTimes.h"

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
        return gap == "-" || (!gap.empty() && gap.find_first_not_of(" \t") == std::string_view::npos);
    }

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
        return Found{i + 1, std::string(r.Text().substr(r.At(i).begin, r.At(i).end - r.At(i).begin)) + " 1:00"};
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
        const std::string preposition(r.Text().substr(r.At(i).begin, r.At(i).end - r.At(i).begin));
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
                    : language == "ru" ? FindRussian : nullptr;
    if (!find) return std::string(text);
    std::string result;
    for (const MessagePart& part : SplitProtected(text)) {
        result += part.translate ? Rewrite(part.text, find) : part.text;
    }
    return result;
}

} // namespace UltraAI::Marian

// core/UltraLocalisation/UltraLocalisationOrder.cpp
// UltraLocalisation::CompareText and CompareNatural, the order of names as a
// person reads them, and ContainsText and StartsWithText, the search of a
// list's filter. A text is read as plain small letters, each with its marks
// (UltraLocalisationLetters.h); the letters decide the order, the marks only
// between texts that are otherwise the same. The letters a language has
// between or after the plain ones - Swedish å ä ö after z, Polish ł after l -
// are kOwnLetters. Self-contained as the module is: no locale of the C
// library, so a list has the same order on every system.
// Version: 1.1.0 - ContainsText and StartsWithText, where a letter without its accent finds the one with it; the capitals of every script in use (Georgian,
//                  Cherokee, full-width Latin, ...)
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
#include "UltraLocalisation/UltraLocalisation.h"

#include "UltraLocalisationLetters.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>

namespace UltraCanvas {
namespace {

// ===== THE LETTERS OF A LANGUAGE =====

// The letter `plain` with `mark` (0: as it is) has a place of its own, the
// `place`th after the letter `after`. `also`: it shares the place with the
// language's own letter there (a German ä in a Danish list).
struct OwnLetter {
    const char* language;
    char32_t plain;
    char32_t mark;
    char32_t after;
    uint8_t place;
    bool also = false;
};

constexpr char32_t kAcute = 0x301, kCircumflex = 0x302, kTilde = 0x303, kBreve = 0x306, kDot = 0x307,
                   kDiaeresis = 0x308, kRing = 0x30A, kDoubleAcute = 0x30B, kCaron = 0x30C, kHorn = 0x31B,
                   kCommaBelow = 0x326, kCedilla = 0x327, kOgonek = 0x328,
                   kHamza = 0x654, kVariant = 0x337, kStroke = 0x338;   // the last two as in the table
constexpr char32_t kAe = 0xE6, kOe = 0x153, kIj = 0x133, kSharpS = 0xDF;

// After CLDR's collation of the languages the framework ships, for the letters
// of the language and its neighbours'. Pairs of letters with a place of their
// own (Czech ch, Hungarian cs, Danish aa) are not in it: in names on a
// computer they are rarely that letter.
constexpr OwnLetter kOwnLetters[] = {
    // Every language: ŋ, and the Cyrillic letters whose code is not their place.
    {"", 'n', kVariant, 'n', 3},
    {"", 0x438, kBreve, 0x438, 4},          // й
    {"", 0x456, 0, 0x438, 1},               // і
    {"", 0x491, 0, 0x433, 1},               // ґ
    {"", 0x454, 0, 0x435, 1},               // є

    // The hamza and the letters it stands on are with the alef, the teh
    // marbuta with the teh, the alef maksura with the yeh.
    {"ar", 0x621, 0, 0x627, 0, true}, {"ar", 0x648, kHamza, 0x627, 0, true}, {"ar", 0x64A, kHamza, 0x627, 0, true},
    {"ar", 0x629, 0, 0x62A, 0, true}, {"ar", 0x649, 0, 0x64A, 0, true},

    {"cs", 'c', kCaron, 'c', 1}, {"cs", 'r', kCaron, 'r', 1}, {"cs", 's', kCaron, 's', 1}, {"cs", 'z', kCaron, 'z', 1},

    {"da", kAe, 0, 'z', 1}, {"da", 'a', kDiaeresis, 'z', 1, true},
    {"da", 'o', kStroke, 'z', 2}, {"da", 'o', kDiaeresis, 'z', 2, true},
    {"da", 'a', kRing, 'z', 3}, {"da", 'u', kDiaeresis, 'y', 0, true},

    {"es", 'n', kTilde, 'n', 1},

    {"hu", 'o', kDiaeresis, 'o', 1}, {"hu", 'o', kDoubleAcute, 'o', 1, true},
    {"hu", 'u', kDiaeresis, 'u', 1}, {"hu", 'u', kDoubleAcute, 'u', 1, true},

    {"pl", 'a', kOgonek, 'a', 1}, {"pl", 'c', kAcute, 'c', 1}, {"pl", 'e', kOgonek, 'e', 1}, {"pl", 'l', kStroke, 'l', 1},
    {"pl", 'n', kAcute, 'n', 1}, {"pl", 'o', kAcute, 'o', 1}, {"pl", 's', kAcute, 's', 1}, {"pl", 'z', kAcute, 'z', 1},
    {"pl", 'z', kDot, 'z', 2},

    {"ro", 'a', kBreve, 'a', 1}, {"ro", 'a', kCircumflex, 'a', 2}, {"ro", 'i', kCircumflex, 'i', 1},
    {"ro", 's', kCommaBelow, 's', 1}, {"ro", 's', kCedilla, 's', 1, true},
    {"ro", 't', kCommaBelow, 't', 1}, {"ro", 't', kCedilla, 't', 1, true},

    {"sv", 'a', kRing, 'z', 1}, {"sv", 'a', kDiaeresis, 'z', 2}, {"sv", kAe, 0, 'z', 2, true},
    {"sv", 'o', kDiaeresis, 'z', 3}, {"sv", 'o', kStroke, 'z', 3, true}, {"sv", 'u', kDiaeresis, 'y', 0, true},

    // A capital I stays with i, as in every other language: a Turkish list
    // has as many English names in it.
    {"tr", 'c', kCedilla, 'c', 1}, {"tr", 'g', kBreve, 'g', 1}, {"tr", 'i', kVariant, 'h', 1},
    {"tr", 'o', kDiaeresis, 'o', 1}, {"tr", 's', kCedilla, 's', 1}, {"tr", 'u', kDiaeresis, 'u', 1},

    {"uk", 0x456, kDiaeresis, 0x438, 2},    // ї

    {"vi", 'a', kBreve, 'a', 1}, {"vi", 'a', kCircumflex, 'a', 2}, {"vi", 'd', kStroke, 'd', 1},
    {"vi", 'e', kCircumflex, 'e', 1}, {"vi", 'o', kCircumflex, 'o', 1}, {"vi", 'o', kHorn, 'o', 2},
    {"vi", 'u', kHorn, 'u', 1},
};

// The rows of `language` ("de-AT" is "de"), none for one without.
struct Letters {
    const OwnLetter* begin = nullptr;
    const OwnLetter* end = nullptr;
};

Letters LettersOf(std::string_view language) {
    language = language.substr(0, language.find_first_of("-_"));
    if (language == "fi") language = "sv";                                        // the same alphabet
    if (language == "nb" || language == "nn" || language == "no") language = "da";
    const auto isOf = [language](const OwnLetter& own) { return language == own.language; };
    if (language.empty()) return {};
    const OwnLetter* begin = std::find_if(std::begin(kOwnLetters), std::end(kOwnLetters), isOf);
    return {begin, std::find_if_not(begin, std::end(kOwnLetters), isOf)};
}

constexpr Letters kEveryLanguage{std::begin(kOwnLetters),
                                 std::find_if(std::begin(kOwnLetters), std::end(kOwnLetters),
                                              [](const OwnLetter& own) { return own.language[0] != '\0'; })};

// ===== READING A TEXT =====

// One letter: where it is in the alphabet, and what it has on it.
struct Letter {
    uint32_t place = 0;
    uint64_t marks = 0;
};

// Characters are 256 apart: room for a language's own after each.
constexpr uint32_t PlaceOf(char32_t c, uint8_t after = 0) { return (static_cast<uint32_t>(c) << 8) + after; }

// What changes the letter before it or is not seen at all: accents, the
// Hebrew and Arabic points, the kana's voice marks, joiners and direction
// marks (a name copied from a Windows dialog begins with one).
bool IsMark(char32_t c) {
    if (c < 0x300) return c == 0xAD;
    if (c <= 0x36F) return true;
    if (c < 0x591) return false;
    if (c <= 0x5C7) return c != 0x5BE && c != 0x5C0 && c != 0x5C3 && c != 0x5C6;
    if (c < 0x64B) return false;
    if (c <= 0x65F || c == 0x670) return true;
    if (c == 0x93C) return true;
    if (c < 0x1AB0) return false;
    return c <= 0x1AFF || (c >= 0x1DC0 && c <= 0x1DFF) || (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) ||
           (c >= 0x2060 && c <= 0x2069) || (c >= 0x20D0 && c <= 0x20FF) || c == 0x3099 || c == 0x309A ||
           (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0xFE20 && c <= 0xFE2F) || c == 0xFEFF;
}

// The letters of the language compared in, asked for only once a letter needs
// them: most names are plain ASCII.
class Alphabet {
public:
    explicit Alphabet(std::string_view language) : language_(language) {}

    const Letters& Own() {
        if (!read_) {
            own_ = language_.empty() ? LettersOf(UltraLocalisation::CurrentLanguage()) : LettersOf(language_);
            read_ = true;
        }
        return own_;
    }

private:
    std::string_view language_;
    Letters own_;
    bool read_ = false;
};

// Whether a search looks at this mark: an accent, a dot, a hamza. Not at the
// vowel points of Hebrew and Arabic, which most texts leave out, nor at what
// no one sees or types.
bool IsSearched(char32_t mark) {
    return (mark >= 0x300 && mark <= 0x36F) || (mark >= 0x653 && mark <= 0x655) || mark == 0x93C ||
           (mark >= 0x1AB0 && mark <= 0x1AFF) || (mark >= 0x1DC0 && mark <= 0x1DFF);
}

// The mark that makes `plain` another letter for a search, one with a key of
// its own wherever it is written, and which of them: the voiced kana, й ї ў of
// Cyrillic and ѓ ќ of Macedonian. 0 for an accent, which one may leave out.
uint8_t OtherLetter(char32_t plain, char32_t mark) {
    switch (mark) {
        case 0x3099: return 1;
        case 0x309A: return 2;
        case kBreve: return plain == 0x438 || plain == 0x443 ? 1 : 0;
        case kDiaeresis: return plain == 0x456 ? 1 : 0;
        case kAcute: return plain == 0x433 || plain == 0x43A ? 1 : 0;
        default: return 0;
    }
}

// The two letters written as one, "ae" of æ; nullptr for any other.
const char* TwoLetters(char32_t plain) {
    switch (plain) {
        case kAe: return "ae";
        case kOe: return "oe";
        case kIj: return "ij";
        case kSharpS: return "ss";
        default: return nullptr;
    }
}

class Reader {
public:
    Reader(std::string_view text, Alphabet& alphabet) : text_(text), alphabet_(alphabet) {}

    // Whether a digit is next - behind a direction mark too, or "\u200E5" and
    // "10" would be compared as letters and "7" as a number, with no order
    // among the three. Goes to the digit.
    bool AtDigit() {
        if (second_ != 0) return false;
        const size_t before = at_;
        while (at_ < text_.size()) {
            const char32_t c = Decode();
            if (IsMark(c)) continue;
            if (c < '0' || c > '9') break;
            --at_;
            return true;
        }
        at_ = before;
        return false;
    }

    // The run of digits that is next.
    std::string_view Digits() {
        const size_t start = at_;
        while (at_ < text_.size() && text_[at_] >= '0' && text_[at_] <= '9') ++at_;
        return text_.substr(start, at_ - start);
    }

    // The next letter with its marks; false at the end.
    bool Next(Letter& out) {
        if (second_ != 0) {
            out = {PlaceOf(second_), 0};
            second_ = 0;
            return true;
        }
        if (at_ >= text_.size()) return false;
        if (NextAscii(out)) return true;
        NextComposed(out);
        return true;
    }

    // The next letter as a search takes it, the same in every language; false
    // at the end.
    bool NextSearched(Letter& out) {
        if (second_ != 0) {
            out = {PlaceOf(second_), 0};
            second_ = 0;
            return true;
        }
        while (at_ < text_.size()) {
            if (NextAscii(out)) return true;
            Marks marks, searched;
            const char32_t plain = ReadLetter(marks);
            uint8_t other = 0;
            for (int i = 0; i < marks.count; ++i) {
                // I, i, İ and ı: which is the capital of which is the language's.
                if (plain == 'i' && (marks.at[i] == kDot || marks.at[i] == kVariant)) continue;
                if (const uint8_t of = OtherLetter(plain, marks.at[i])) other = of;
                else if (IsSearched(marks.at[i])) searched.Add(marks.at[i]);
            }
            if (plain == 0 && searched.count == 0) continue;     // nothing but what no one sees
            out.place = PlaceOf(plain, other);
            if (const char* two = TwoLetters(plain)) {
                out.place = PlaceOf(static_cast<char32_t>(two[0]));
                second_ = static_cast<char32_t>(two[1]);
                searched.Add(kVariant);
            }
            out.marks = searched.Packed();
            return true;
        }
        return false;
    }

private:
    // The marks on a letter, in one order however the text has them ("ệ" has
    // three spellings).
    struct Marks {
        static constexpr int kMost = 4;
        char32_t at[kMost] = {};
        int count = 0;

        void Add(char32_t mark) {
            if (count == kMost) return;
            int i = count++;
            for (; i > 0 && at[i - 1] > mark; --i) at[i] = at[i - 1];
            at[i] = mark;
        }
        bool Take(char32_t mark, bool keep) {
            char32_t* end = at + count;
            char32_t* found = std::find(at, end, mark);
            if (found == end) return false;
            if (!keep) { std::copy(found + 1, end, found); --count; }
            return true;
        }
        uint64_t Packed() const {
            uint64_t packed = 0;
            for (int i = 0; i < kMost; ++i) packed = (packed << 16) | (i < count ? at[i] & 0xFFFF : 0);
            return packed;
        }
    };

    // ASCII before ASCII has nothing on it; before anything else it may have
    // an accent, written as a character of its own.
    bool NextAscii(Letter& out) {
        const unsigned char byte = static_cast<unsigned char>(text_[at_]);
        if (byte >= 0x80 || (at_ + 1 < text_.size() && static_cast<unsigned char>(text_[at_ + 1]) >= 0x80)) return false;
        ++at_;
        out = {PlaceOf(byte >= 'A' && byte <= 'Z' ? byte + 32 : byte), 0};
        return true;
    }

    // The character at at_, which it moves on; a byte that is no UTF-8 is one
    // of its own, after every character.
    char32_t Decode() {
        const auto byteAt = [this](size_t i) { return static_cast<unsigned char>(text_[i]); };
        const unsigned char lead = byteAt(at_);
        const int more = lead < 0x80 ? 0 : (lead & 0xE0) == 0xC0 ? 1 : (lead & 0xF0) == 0xE0 ? 2 : (lead & 0xF8) == 0xF0 ? 3 : -1;
        char32_t c = more <= 0 ? lead : lead & (0x3F >> more);
        bool whole = more >= 0 && at_ + more < text_.size();
        for (int i = 1; whole && i <= more; ++i) {
            whole = (byteAt(at_ + i) & 0xC0) == 0x80;
            c = (c << 6) | (byteAt(at_ + i) & 0x3F);
        }
        // Nor is a character written in more bytes than it takes: a "5" of two
        // bytes would be a digit that Digits() does not find.
        constexpr char32_t kLeast[] = {0, 0x80, 0x800, 0x10000};
        if (!whole || c < kLeast[more] || c > 0x10FFFF) { c = 0x110000u + lead; ++at_; return c; }
        at_ += static_cast<size_t>(more) + 1;
        return c;
    }

    // The letter at at_, which it moves on, as a plain small one and its marks;
    // 0 where the text ends in marks alone.
    char32_t ReadLetter(Marks& marks) {
        char32_t plain = 0;
        while (at_ < text_.size() && plain == 0) {
            const char32_t c = Decode();
            if (IsMark(c)) marks.Add(c); else plain = c;
        }
        if (plain >= 'A' && plain <= 'Z') plain += 32;
        else if (plain == 0xA0) plain = ' ';
        else if (plain >= 0xC0) TakeApart(plain, marks);
        while (at_ < text_.size() && static_cast<unsigned char>(text_[at_]) >= 0x80) {
            const size_t before = at_;
            const char32_t c = Decode();
            if (!IsMark(c)) { at_ = before; break; }
            marks.Add(c);
        }
        return plain;
    }

    // A letter that is not a plain small one: into that and its marks.
    static void TakeApart(char32_t& letter, Marks& marks) {
        using namespace LocalisationDetail;
        const auto* parts = std::lower_bound(std::begin(kLetterParts), std::end(kLetterParts), letter,
                                             [](const LetterParts& p, char32_t c) { return p.letter < c; });
        if (parts != std::end(kLetterParts) && parts->letter == letter) {
            letter = parts->plain;
            for (const uint16_t mark : parts->marks) if (mark) marks.Add(mark);
            return;
        }
        const auto* run = std::upper_bound(std::begin(kCapitalRuns), std::end(kCapitalRuns), letter,
                                           [](char32_t c, const CapitalRun& r) { return c < r.first; });
        if (run == std::begin(kCapitalRuns)) return;
        --run;
        const auto from = static_cast<int32_t>(letter - run->first);
        if (letter <= run->last && from % run->step == 0) letter = static_cast<char32_t>(static_cast<int32_t>(letter) + run->distance);
    }

    void NextComposed(Letter& out) {
        Marks marks;
        const char32_t plain = ReadLetter(marks);
        out.place = PlaceOf(plain);
        if (!TakeOwn(alphabet_.Own(), plain, marks, out.place) && !TakeOwn(kEveryLanguage, plain, marks, out.place)) {
            if (const char* two = TwoLetters(plain)) {
                out.place = PlaceOf(static_cast<char32_t>(two[0]));
                second_ = static_cast<char32_t>(two[1]);
                marks.Add(kVariant);
            }
        }
        out.marks = marks.Packed();
    }

    // The place of a letter `letters` has as its own, taking the mark that
    // makes it one out of `marks` - or leaving it, to tell two that share a
    // place apart.
    static bool TakeOwn(const Letters& letters, char32_t plain, Marks& marks, uint32_t& place) {
        const OwnLetter* bare = nullptr;
        for (const OwnLetter* own = letters.begin; own != letters.end; ++own) {
            if (own->plain != plain) continue;
            if (own->mark == 0) { bare = own; continue; }
            if (!marks.Take(own->mark, own->also)) continue;
            place = PlaceOf(own->after, own->place);
            return true;
        }
        if (!bare) return false;
        place = PlaceOf(bare->after, bare->place);
        if (bare->also) marks.Add(kVariant);
        return true;
    }

    std::string_view text_;
    Alphabet& alphabet_;
    size_t at_ = 0;
    char32_t second_ = 0;      // the second letter of æ, œ, ĳ or ß, still to come
};

// 7 before 10, 007 as 7.
int CompareDigits(std::string_view a, std::string_view b) {
    const auto withoutZeros = [](std::string_view digits) {
        return digits.substr(std::min(digits.find_first_not_of('0'), digits.size() - 1));
    };
    a = withoutZeros(a);
    b = withoutZeros(b);
    if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
    const int c = a.compare(b);
    return c < 0 ? -1 : c > 0 ? 1 : 0;
}

int Compare(std::string_view left, std::string_view right, std::string_view language, bool natural) {
    Alphabet alphabet(language);
    Reader a(left, alphabet), b(right, alphabet);
    int marks = 0;             // the first difference in the marks
    for (;;) {
        if (natural && a.AtDigit() && b.AtDigit()) {
            if (const int c = CompareDigits(a.Digits(), b.Digits()); c != 0) return c;
            continue;
        }
        Letter la, lb;
        const bool hasA = a.Next(la), hasB = b.Next(lb);
        if (!hasA || !hasB) return hasA ? 1 : hasB ? -1 : marks;
        if (la.place != lb.place) return la.place < lb.place ? -1 : 1;
        if (marks == 0 && la.marks != lb.marks) marks = la.marks < lb.marks ? -1 : 1;
    }
}

// Whether a letter as typed finds one in a text: an accent that was typed has
// to be there, one that was not may be.
bool IsFoundBy(const Letter& typed, const Letter& letter) {
    if (typed.place != letter.place) return false;
    if (typed.marks == letter.marks) return true;
    for (uint64_t marks = typed.marks; marks != 0; marks <<= 16) {
        bool there = false;
        for (uint64_t rest = letter.marks; rest != 0 && !there; rest <<= 16) there = (rest >> 48) == (marks >> 48);
        if (!there) return false;
    }
    return true;
}

// Whether `text` goes on with `part`, from where both stand.
enum class Found { Yes, No, TooShort };

Found GoesOnWith(Reader text, Reader part) {
    for (Letter typed, letter;;) {
        if (!part.NextSearched(typed)) return Found::Yes;
        if (!text.NextSearched(letter)) return Found::TooShort;
        if (!IsFoundBy(typed, letter)) return Found::No;
    }
}

}  // namespace

int UltraLocalisation::CompareText(std::string_view left, std::string_view right, std::string_view language) {
    return Compare(left, right, language, false);
}

int UltraLocalisation::CompareNatural(std::string_view left, std::string_view right, std::string_view language) {
    return Compare(left, right, language, true);
}

bool UltraLocalisation::ContainsText(std::string_view text, std::string_view part) {
    Alphabet unused({});
    Reader at(text, unused), wanted(part, unused);
    Letter first, letter;
    if (!wanted.NextSearched(first)) return true;
    while (at.NextSearched(letter)) {
        if (!IsFoundBy(first, letter)) continue;
        const Found rest = GoesOnWith(at, wanted);
        if (rest != Found::No) return rest == Found::Yes;    // too short here is too short further on
    }
    return false;
}

bool UltraLocalisation::StartsWithText(std::string_view text, std::string_view part) {
    Alphabet unused({});
    return GoesOnWith(Reader(text, unused), Reader(part, unused)) == Found::Yes;
}

}  // namespace UltraCanvas

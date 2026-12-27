// core/UltraLocalisation/UltraLocalisationOrder.cpp
// UltraLocalisation::CompareText and CompareNatural: the order of names as a
// person reads them. A text is read as plain small letters, each with its
// marks (UltraLocalisationLetters.h); the letters decide, the marks only
// between texts that are otherwise the same. The letters a language has
// between or after the plain ones - Swedish å ä ö after z, Polish ł after l -
// are kOwnLetters. Self-contained as the module is: no locale of the C
// library, so a list has the same order on every system.
// Version: 1.0.0
// Last Modified: 2026-12-27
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
        const unsigned char byte = static_cast<unsigned char>(text_[at_]);
        // ASCII before ASCII has nothing on it; before anything else it may
        // have an accent, written as a character of its own.
        if (byte < 0x80 && (at_ + 1 >= text_.size() || static_cast<unsigned char>(text_[at_ + 1]) < 0x80)) {
            ++at_;
            out = {PlaceOf(byte >= 'A' && byte <= 'Z' ? byte + 32 : byte), 0};
            return true;
        }
        return NextComposed(out);
    }

private:
    static constexpr int kMaxMarks = 4;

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

    bool NextComposed(Letter& out) {
        char32_t marks[kMaxMarks];
        int count = 0;
        // Kept in one order, however the text has them ("ệ" has three spellings).
        const auto add = [&](char32_t mark) {
            if (count == kMaxMarks) return;
            int at = count++;
            for (; at > 0 && marks[at - 1] > mark; --at) marks[at] = marks[at - 1];
            marks[at] = mark;
        };
        char32_t plain = 0;
        while (at_ < text_.size() && plain == 0) {
            const char32_t c = Decode();
            if (IsMark(c)) add(c); else plain = c;
        }
        if (plain >= 'A' && plain <= 'Z') plain += 32;
        else if (plain == 0xA0) plain = ' ';
        else if (plain >= 0xC0 && plain <= 0xFFFF) {
            const auto* found = std::lower_bound(std::begin(LocalisationDetail::kLetterParts),
                                                 std::end(LocalisationDetail::kLetterParts), plain,
                                                 [](const LocalisationDetail::LetterParts& p, char32_t c) { return p.letter < c; });
            if (found != std::end(LocalisationDetail::kLetterParts) && found->letter == plain) {
                plain = found->plain;
                for (const uint16_t mark : found->marks) if (mark) add(mark);
            }
        }
        while (at_ < text_.size() && static_cast<unsigned char>(text_[at_]) >= 0x80) {
            const size_t before = at_;
            const char32_t c = Decode();
            if (!IsMark(c)) { at_ = before; break; }
            add(c);
        }

        out.place = PlaceOf(plain);
        if (!TakeOwn(alphabet_.Own(), plain, marks, count, out.place) && !TakeOwn(kEveryLanguage, plain, marks, count, out.place)) {
            // Two letters written as one.
            const char* two = plain == kAe ? "ae" : plain == kOe ? "oe" : plain == kIj ? "ij" : plain == kSharpS ? "ss" : nullptr;
            if (two) {
                out.place = PlaceOf(static_cast<char32_t>(two[0]));
                second_ = static_cast<char32_t>(two[1]);
                add(kVariant);
            }
        }
        out.marks = 0;
        for (int i = 0; i < kMaxMarks; ++i) out.marks = (out.marks << 16) | (i < count ? marks[i] & 0xFFFF : 0);
        return true;
    }

    // The place of a letter `letters` has as its own, taking the mark that
    // makes it one out of `marks`.
    static bool TakeOwn(const Letters& letters, char32_t plain, char32_t (&marks)[kMaxMarks], int& count, uint32_t& place) {
        const OwnLetter* bare = nullptr;
        for (const OwnLetter* own = letters.begin; own != letters.end; ++own) {
            if (own->plain != plain) continue;
            if (own->mark == 0) { bare = own; continue; }
            char32_t* end = marks + count;
            char32_t* mark = std::find(marks, end, own->mark);
            if (mark == end) continue;
            place = PlaceOf(own->after, own->place);
            if (own->also) return true;              // the mark stays, to tell the two apart
            std::copy(mark + 1, end, mark);
            --count;
            return true;
        }
        if (!bare) return false;
        place = PlaceOf(bare->after, bare->place);
        if (bare->also && count < kMaxMarks) marks[count++] = kVariant;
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

}  // namespace

int UltraLocalisation::CompareText(std::string_view left, std::string_view right, std::string_view language) {
    return Compare(left, right, language, false);
}

int UltraLocalisation::CompareNatural(std::string_view left, std::string_view right, std::string_view language) {
    return Compare(left, right, language, true);
}

}  // namespace UltraCanvas

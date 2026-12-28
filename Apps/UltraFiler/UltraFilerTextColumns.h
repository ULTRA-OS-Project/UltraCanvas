// Apps/UltraFiler/UltraFilerTextColumns.h
// Columns of a text in a fixed-width face: how many cells a text takes, and
// padding it to a number of them - for the texts UltraFiler lines up itself,
// the connection log's labels and the folder export's listing. Counted in
// cells, not in bytes or characters: a Chinese, Japanese or Korean character
// takes two, a combining mark (a Thai vowel sign, a Hebrew point) none, so a
// translated label and a name in any script line up like "Status:" does.
//
// Header-only and without a framework dependency, so
// Tests/FilerConnectionLogTest.cpp checks it on any build.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace UltraCanvas {

// The cells one character takes: 0, 1 or 2.
inline std::size_t TextColumnsOfCharacter(uint32_t cp) {
    struct Range { uint32_t from, to; };
    // Marks drawn over or under the character before them, and the
    // characters that only steer the text's direction.
    static constexpr Range kMarks[] = {
        {0x0300, 0x036F}, {0x0483, 0x0489}, {0x0591, 0x05BD}, {0x05BF, 0x05BF},
        {0x05C1, 0x05C2}, {0x05C4, 0x05C5}, {0x05C7, 0x05C7}, {0x0610, 0x061A},
        {0x064B, 0x065F}, {0x0670, 0x0670}, {0x06D6, 0x06DC}, {0x0900, 0x0902},
        {0x093A, 0x093A}, {0x093C, 0x093C}, {0x0941, 0x0948}, {0x094D, 0x094D},
        {0x0E31, 0x0E31}, {0x0E34, 0x0E3A}, {0x0E47, 0x0E4E}, {0x200B, 0x200F},
        {0x202A, 0x202E}, {0x2060, 0x2069}, {0x20D0, 0x20F0}, {0xFE00, 0xFE0F},
        {0xFE20, 0xFE2F}, {0xFEFF, 0xFEFF},
    };
    // East Asian wide and fullwidth forms, and the emoji.
    static constexpr Range kWide[] = {
        {0x1100, 0x115F}, {0x2E80, 0x303E}, {0x3041, 0x33FF}, {0x3400, 0x4DBF},
        {0x4E00, 0x9FFF}, {0xA000, 0xA4CF}, {0xA960, 0xA97F}, {0xAC00, 0xD7A3},
        {0xF900, 0xFAFF}, {0xFE30, 0xFE6F}, {0xFF00, 0xFF60}, {0xFFE0, 0xFFE6},
        {0x1F300, 0x1F64F}, {0x1F680, 0x1F6FF}, {0x1F900, 0x1F9FF}, {0x20000, 0x3FFFD},
    };
    if (cp < 0x0300) return 1;
    for (const Range& r : kMarks)
        if (cp >= r.from && cp <= r.to) return 0;
    for (const Range& r : kWide)
        if (cp >= r.from && cp <= r.to) return 2;
    return 1;
}

// Calls `take` with every character of a UTF-8 text until it returns false.
// A byte that is no UTF-8 is passed as U+FFFD.
template <typename Take>
void ForEachCharacter(const std::string& text, Take take) {
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char lead = static_cast<unsigned char>(text[i]);
        const std::size_t length = lead < 0x80             ? 1
                                   : (lead & 0xE0) == 0xC0 ? 2
                                   : (lead & 0xF0) == 0xE0 ? 3
                                   : (lead & 0xF8) == 0xF0 ? 4
                                                           : 0;
        uint32_t cp = length <= 1   ? lead
                      : length == 2 ? lead & 0x1Fu
                      : length == 3 ? lead & 0x0Fu
                                    : lead & 0x07u;
        std::size_t taken = 1;
        while (taken < length && i + taken < text.size()) {
            const unsigned char next = static_cast<unsigned char>(text[i + taken]);
            if ((next & 0xC0) != 0x80) break;
            cp = (cp << 6) | (next & 0x3Fu);
            ++taken;
        }
        if (!take(taken == length ? cp : 0xFFFDu)) return;
        i += taken;
    }
}

// The cells a UTF-8 text takes. A byte that is no UTF-8 counts as one.
inline std::size_t TextColumns(const std::string& text) {
    std::size_t columns = 0;
    ForEachCharacter(text, [&columns](uint32_t cp) {
        columns += TextColumnsOfCharacter(cp);
        return true;
    });
    return columns;
}

// `text` with blanks behind it (PadColumnsRight) or in front of it
// (PadColumnsLeft) up to `width` cells; a wider text stays as it is.
inline std::string PadColumnsRight(const std::string& text, std::size_t width) {
    const std::size_t columns = TextColumns(text);
    return columns >= width ? text : text + std::string(width - columns, ' ');
}

inline std::string PadColumnsLeft(const std::string& text, std::size_t width) {
    const std::size_t columns = TextColumns(text);
    return columns >= width ? text : std::string(width - columns, ' ') + text;
}

// ===== RIGHT-TO-LEFT WORDS IN A LINE OF COLUMNS =====
// A line whose columns are filled with blanks runs left to right, whatever the
// language: that is what lines its columns up. An Arabic or Hebrew word in it
// turns the numbers behind it around ("3 bytes  2026-12-27" was shown with the
// date reversed and in front of the unit), and as the line's first letter it
// turns the whole line. The invisible direction marks below keep each piece in
// its column. A text without such a letter comes back as it is, so in the
// other languages nothing is added.

inline constexpr const char* kLeftToRightMark = "\xE2\x80\x8E";   // U+200E
inline constexpr const char* kRightToLeftMark = "\xE2\x80\x8F";   // U+200F

// A letter written from right to left: Hebrew, Arabic, Syriac, Thaana, N'Ko, ...
inline bool IsRightToLeftCharacter(uint32_t cp) {
    return (cp >= 0x05BE && cp <= 0x08FF && !(cp >= 0x0660 && cp <= 0x066C) &&
            TextColumnsOfCharacter(cp) != 0) ||
           cp == 0x200F || (cp >= 0xFB1D && cp <= 0xFDFF) || (cp >= 0xFE70 && cp <= 0xFEFE) ||
           (cp >= 0x10800 && cp <= 0x10FFF) || (cp >= 0x1E800 && cp <= 0x1EFFF);
}

inline bool HasRightToLeft(const std::string& text) {
    bool found = false;
    ForEachCharacter(text, [&found](uint32_t cp) {
        found = IsRightToLeftCharacter(cp);
        return !found;
    });
    return found;
}

// One column's text: a right-to-left one is read as such, its digits and its
// colon included, and what follows it is not drawn into it.
inline std::string ColumnText(const std::string& text) {
    if (!HasRightToLeft(text)) return text;
    return std::string(kRightToLeftMark) + text + kRightToLeftMark + kLeftToRightMark;
}

// A path or a date behind the right-to-left text `beside`: it keeps its slash
// in front and its digits in order.
inline std::string LeftToRightBeside(const std::string& text, const std::string& beside) {
    if (text.empty() || !HasRightToLeft(beside)) return text;
    return std::string(kLeftToRightMark) + text + kLeftToRightMark;
}

// A whole line of columns. One that has a right-to-left letter before any
// other gets the mark that makes it run left to right all the same.
inline std::string ColumnLine(const std::string& line) {
    bool turned = false;
    ForEachCharacter(line, [&turned](uint32_t cp) {
        turned = IsRightToLeftCharacter(cp);
        const bool letter = (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') ||
                            (cp >= 0x00C0 && cp < 0x2000) || cp == 0x200E || cp >= 0x3040;
        return !turned && !letter;
    });
    return turned ? kLeftToRightMark + line : line;
}

} // namespace UltraCanvas

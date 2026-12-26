// UltraAI/adapters/marian/src/MarianMessageText.cpp
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module

#include "MarianMessageText.h"

#include "MarianUnicode.h"

#include <algorithm>
#include <array>

namespace UltraAI::Marian {

namespace {

bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
bool IsLineBreak(char c) { return c == '\n' || c == '\r'; }

bool StartsWith(std::string_view text, std::string_view start) {
    return text.substr(0, start.size()) == start;
}

// Words that end in a full stop inside a sentence, without it and in small
// letters. A single letter ("z. B.", "J. Meyer") counts always.
bool IsAbbreviation(std::string_view word, const std::string& language) {
    static constexpr std::array<std::string_view, 26> german = {
        "abs", "art", "bspw", "bzw", "ca", "dr", "evtl", "fr", "geb", "ggf", "hr", "inkl", "max",
        "min", "mind", "nr", "prof", "str", "tel", "u.a", "vgl", "z.b", "d.h", "z.t", "zzgl", "o.ä"};
    static constexpr std::array<std::string_view, 16> english = {
        "approx", "dept", "dr", "e.g", "i.e", "jr", "mr", "mrs", "ms", "no", "prof", "sr", "st",
        "tel", "vs", "fig"};
    static constexpr std::array<std::string_view, 16> russian = {
        "г", "ул", "д", "кв", "руб", "коп", "тыс", "млн", "млрд", "стр", "им", "см", "тел", "т.е",
        "т.к", "напр"};
    static constexpr std::array<std::string_view, 21> spanish = {
        "aprox", "av", "avda", "dr", "dra", "ej", "gral", "min", "máx", "mín", "núm", "p.ej", "pág", "prof", "sr", "sra",
        "srta", "tel", "ud", "uds", "vd"};
    static constexpr std::array<std::string_view, 19> portuguese = {
        "aprox", "av", "dr", "dra", "ex", "exmo", "exma", "máx", "min", "mín", "núm", "p.ex", "pág", "prof", "profa", "sr",
        "sra", "srta", "tel"};
    static constexpr std::array<std::string_view, 20> french = {
        "apt", "av", "bd", "cf", "dr", "env", "ex", "max", "min", "mlle", "mm", "mme", "nb", "p.ex", "pr", "st", "ste",
        "tél", "tel", "vol"};
    std::string lowered(word);
    for (char& c : lowered) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    const auto in = [&](const auto& list) {
        return std::find(list.begin(), list.end(), std::string_view(lowered)) != list.end();
    };
    if (language == "de") return in(german);
    if (language == "ru") return in(russian);
    if (language == "es") return in(spanish);
    if (language == "pt") return in(portuguese);
    if (language == "fr") return in(french);
    return in(english);
}

// Whether the full stop after `before` belongs to a word or a number.
bool StopBelongsToWord(std::string_view before, const std::string& language) {
    size_t start = before.size();
    while (start > 0 && !IsSpace(before[start - 1]) && before[start - 1] != '(') --start;
    const std::string_view word = before.substr(start);
    if (word.empty()) return false;

    size_t used = 0;
    if (IsLetter(DecodeUtf8(word, 0, used)) && used == word.size()) return true;   // one letter

    const bool number = std::all_of(word.begin(), word.end(),
                                    [](char c) { return IsDigit(static_cast<unsigned char>(c)); });
    if (number) {
        // "1. Milch" in a list; and "am 3. Mai", which German writes so.
        const bool first = std::all_of(before.begin(), before.begin() + static_cast<long>(start), IsSpace);
        return first || (language == "de" && word.size() <= 2);
    }
    return IsAbbreviation(word, language);
}

// The bytes of a closing quote or bracket at `at`; 0 when there is none.
size_t CloserAt(std::string_view text, size_t at) {
    static constexpr std::string_view closers[] = {
        "\"", "'", ")", "]", "\xE2\x80\x9C", "\xE2\x80\x9D", "\xE2\x80\x99", "\xC2\xBB", "\xC2\xAB"};
    for (std::string_view c : closers) if (StartsWith(text.substr(at), c)) return c.size();
    return 0;
}

// The end of the protected stretch that starts at `at`; `at` when none does.
size_t ProtectedEnd(std::string_view text, size_t at) {
    const std::string_view rest = text.substr(at);
    const bool wordStarts = at == 0 || IsSpace(text[at - 1]) || text[at - 1] == '(';

    size_t used = 0;
    const char32_t c = DecodeUtf8(text, at, used);
    if (c != kInvalidCharacter && IsEmoji(c)) {
        size_t end = at;
        while (end < text.size()) {
            const char32_t next = DecodeUtf8(text, end, used);
            if (next == kInvalidCharacter || !IsEmoji(next)) break;
            end += used;
        }
        return end;
    }
    if (rest.front() == '`') {
        const size_t close = text.find('`', at + 1);
        return close == std::string_view::npos ? at : close + 1;
    }
    if (!wordStarts) return at;

    size_t end = at;
    while (end < text.size() && !IsSpace(text[end])) ++end;
    std::string_view word = text.substr(at, end - at);
    const bool link = StartsWith(word, "http://") || StartsWith(word, "https://") ||
                      StartsWith(word, "www.") || StartsWith(word, "mailto:");
    const bool tag = word.size() > 1 && (word.front() == '@' || word.front() == '#') &&
                     !IsSpace(word[1]) && word[1] != word.front();
    const size_t atSign = word.find('@');
    const bool mail = atSign != std::string_view::npos && atSign > 0 &&
                      word.find('.', atSign) != std::string_view::npos;
    if (!link && !tag && !mail) return at;
    // The sentence's own punctuation is not part of it.
    while (word.size() > 1 && std::string_view(".,;:!?)\"'").find(word.back()) != std::string_view::npos) {
        word.remove_suffix(1);
    }
    return at + word.size();
}

void Append(std::vector<MessagePart>& parts, std::string_view text, bool translate) {
    if (text.empty()) return;
    if (!parts.empty() && parts.back().translate == translate && !translate) {
        parts.back().text += text;
    } else {
        parts.push_back({std::string(text), translate});
    }
}

// "ok" is a whole message in every language, and through English one comes
// back as a question.
bool SaysOk(std::string_view text) {
    while (!text.empty() && std::string_view(" .!?").find(text.back()) != std::string_view::npos) text.remove_suffix(1);
    while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
    return text == "ok" || text == "Ok" || text == "OK" || text == "okay" || text == "Okay";
}

size_t CountOf(std::string_view text, std::string_view what) {
    size_t count = 0;
    for (size_t at = text.find(what); at != std::string_view::npos; at = text.find(what, at + what.size())) ++count;
    return count;
}

} // namespace

bool HasLetters(std::string_view text) {
    for (size_t at = 0, used = 0; at < text.size(); at += used) {
        const char32_t c = DecodeUtf8(text, at, used);
        if (c != kInvalidCharacter && IsLetter(c)) return true;
    }
    return false;
}

std::vector<MessagePart> SplitSentences(std::string_view text, const std::string& language) {
    std::vector<MessagePart> parts;
    const auto add = [&](size_t from, size_t to) {
        const std::string_view sentence = text.substr(from, to - from);
        Append(parts, sentence, HasLetters(sentence));
    };

    size_t start = 0;               // of the sentence being read
    size_t at = 0;
    while (at < text.size()) {
        if (IsSpace(text[at]) && at == start) {         // between sentences
            Append(parts, text.substr(at, 1), false);
            start = ++at;
            continue;
        }
        if (IsLineBreak(text[at])) {
            size_t end = at;
            while (end > start && IsSpace(text[end - 1])) --end;
            add(start, end);
            Append(parts, text.substr(end, at - end), false);
            start = at;
            continue;
        }
        const size_t protectedEnd = ProtectedEnd(text, at);
        if (protectedEnd > at) {                        // a link's dots end nothing
            at = protectedEnd;
            continue;
        }

        // The marks that can end a sentence, and quotes or brackets after them.
        size_t end = at;
        bool onlyStops = true;
        while (end < text.size()) {
            if (text[end] == '.') ++end;
            else if (text[end] == '!' || text[end] == '?') { onlyStops = false; ++end; }
            else if (StartsWith(text.substr(end), "\xE2\x80\xA6")) end += 3;    // the ellipsis
            else break;
        }
        if (end == at) {
            size_t used = 0;
            DecodeUtf8(text, at, used);
            at += used;
            continue;
        }
        const bool singleStop = onlyStops && end == at + 1 && text[at] == '.';
        bool closed = false;
        while (const size_t closer = end < text.size() ? CloserAt(text, end) : 0) {
            end += closer;
            closed = true;
        }

        size_t next = end;
        while (next < text.size() && (text[next] == ' ' || text[next] == '\t')) ++next;
        bool ends = next > end || next == text.size() || IsLineBreak(text[next]);
        if (ends && next < text.size() && !IsLineBreak(text[next])) {
            size_t used = 0;
            const bool smallNext = IsSmallLetter(DecodeUtf8(text, next, used));
            // Chat writes "hallo! wie gehts" in small letters, but not after
            // a full stop, and `"Wirklich?" fragte er` is one sentence.
            if (smallNext && (onlyStops || closed)) ends = false;
            if (singleStop && StopBelongsToWord(text.substr(start, at - start), language)) ends = false;
        }
        if (ends) {
            add(start, end);
            start = end;
        }
        at = end;
    }
    size_t end = text.size();
    while (end > start && IsSpace(text[end - 1])) --end;
    add(start, end);
    Append(parts, text.substr(end), false);
    return parts;
}

std::vector<MessagePart> SplitProtected(std::string_view text) {
    std::vector<MessagePart> parts;
    size_t start = 0;
    size_t at = 0;
    while (at < text.size()) {
        const size_t end = ProtectedEnd(text, at);
        if (end == at) {
            size_t used = 0;
            DecodeUtf8(text, at, used);
            at += used;
            continue;
        }
        Append(parts, text.substr(start, at - start), true);
        Append(parts, text.substr(at, end - at), false);
        start = at = end;
    }
    Append(parts, text.substr(start), true);
    return parts;
}

std::string TranslateAroundProtected(
    const std::string& sentence,
    const std::function<std::string(const std::string&)>& translate) {
    // Text by itself, the spaces around it kept.
    const auto translateText = [&](const std::string& text) {
        if (!HasLetters(text) || SaysOk(text)) return text;
        const size_t first = text.find_first_not_of(' ');
        const size_t last = text.find_last_not_of(' ');
        return text.substr(0, first) + translate(text.substr(first, last - first + 1)) + text.substr(last + 1);
    };

    const std::vector<MessagePart> parts = SplitProtected(sentence);
    const auto isText = [](const MessagePart& p) { return p.translate && HasLetters(p.text); };
    const auto first = std::find_if(parts.begin(), parts.end(), isText);
    if (first == parts.end()) return sentence;
    const auto last = std::find_if(parts.rbegin(), parts.rend(), isText).base();

    std::string before, middle, after;
    for (auto p = parts.begin(); p != first; ++p) before += p->text;
    for (auto p = first; p != last; ++p) middle += p->text;
    for (auto p = last; p != parts.end(); ++p) after += p->text;

    std::string translated = translateText(middle);
    const bool allThere = std::all_of(first, last, [&](const MessagePart& p) {
        return p.translate || CountOf(translated, p.text) == CountOf(middle, p.text);
    });
    if (!allThere) {
        translated.clear();
        for (auto p = first; p != last; ++p) translated += p->translate ? translateText(p->text) : p->text;
    }
    return before + translated + after;
}

} // namespace UltraAI::Marian

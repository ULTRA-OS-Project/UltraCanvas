// UltraAI/adapters/marian/src/MarianMessageText.cpp
// Version: 0.3.0 - Japanese and Chinese: no spaces, and marks of their own
// Version: 0.2.0 - the abbreviations and sentence ends of 21 more languages
// Version: 0.1.0
// Last Modified: 2026-12-31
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
    struct Abbreviations { std::string_view language; std::string_view words; };
    static constexpr Abbreviations known[] = {
        {"ar", " \u0625\u0644\u062E \u0627\u0644\u062E \u062A\u0644 "},
        {"ca", " aprox av avda c dr dra etc ex màx mín núm p.ex pl prof pàg sr sra sta tel "},
        {"cs", " apod atd doc dr hod ing kpt kč max mgr min mudr např nám obr odd popř př resp str sv tel tj tzn tzv "
               "tř ul viz vč č čp "},
        {"da", " adr afd bl.a ca d.v.s dr dvs etc evt f.eks hr inkl jf kl kr maks max mht nr osv pga prof sml stk "
               "tel tlf vedr "},
        {"de", " abs art bspw bzw ca d.h dr evtl fr geb ggf hr inkl max min mind nr o.ä prof str tel u.a vgl z.b z.t "
               "zzgl "},
        {"el", " αρ δηλ δρ ευρ κ.ά κ.λπ κα κκ κλπ λ.χ λεωφ μ.μ οδ π.μ π.χ πλ σελ τηλ χλμ "},
        {"en", " approx dept dr e.g fig i.e jr mr mrs ms no prof sr st tel vs "},
        {"es", " aprox av avda dr dra ej gral min máx mín núm p.ej prof pág sr sra srta tel ud uds vd "},
        {"fi", " alk ark em esim eur huom jne joht kaup klo kpl ks ltk maks min ml mm mrd nro ns prof puh s.o tri ts "
               "vrt vs vt yht "},
        {"fr", " apt av bd cf dr env ex max min mlle mm mme nb p.ex pr st ste tel tél vol "},
        {"hi", " डॉ प्रो श्री "},
        {"hu", " db dr du fsz ft id ill kb kft krt max min ny pl prof stb sz szt tel u ur ún "},
        {"id", " bpk dll dr drs dsb dst gg hlm hr ir jl jln kab kec kel km no p.s prof rp sbb sdr sdri telp tgl thn "
               "yth "},
        {"it", " arch avv ca dott dott.ssa dr dr.ssa ecc es geom ing max min n.b nr p.es p.zza pag prof prof.ssa rag "
               "sig sig.na sig.ra sigg spett tel "},
        {"nb", " adr avd bl.a ca dr dvs e.l etc evt f.eks frk hr iflg inkl jf kl kr maks mht mrd nr osv pga prof st "
               "stk tlf vs "},
        {"nl", " a.u.b afd bijv blz bv ca d.m.v d.w.z dhr dr drs e.d enz evt excl gem incl ing ir jl max mevr min mr "
               "mw n.a.v nl nr o.a prof resp s.v.p st str t.a.v t/m tel z.s.m "},
        {"pl", " al cd cz dr godz gr hab inż itd itp jw k.o kol ks lek lic m.in max mec mgr min mjr mld mln n.p np "
               "nr os pl pok por pow prof przyp pt r ryc sp str tel tj tys tzn tzw ul w.w wg woj ww zob zł św "},
        {"pt", " aprox av dr dra ex exma exmo min máx mín núm p.ex prof profa pág sr sra srta tel "},
        {"ro", " aprox art bd bl cca cf dl dna dr dvs ec ex fam ing jr lt max min nr obs ora p.s pag prof sc sf st "
               "str tel tl ș.a șos "},
        {"ru", " г д им кв коп млн млрд напр руб см стр т.е т.к тел тыс ул "},
        {"sv", " adr avd bl.a ca d.v.s dr dvs e.d etc ev exkl f.d f.n f.ö fm fr i.o.m inkl kap kl kr m.a.o m.m max "
               "mm mvh nr o.d o.s.a o.s.v osv p.g.a prof resp st t.ex t.o.m tel tfn "},
        {"tr", " apt av bkz blv bşk cad cd doç dr hz km krş mah max min müh no nr prof s sk sn sok st tel tl vb vd "
               "vs yrd yy ör örn şti "},
        {"uk", " буд вул гр грн див кв км коп млн млрд напр обл оф пл пр просп проф р с св см стор т.д т.зв т.п тел "
               "тис ім "},
        {"vi", " bs gs p.s q ths tp tr ts tt vd vnđ "},
    };
    std::string lowered = " ";
    for (size_t at = 0, used = 0; at < word.size(); at += used) {
        const char32_t c = SmallLetter(DecodeUtf8(word, at, used));
        if (c == kInvalidCharacter) return false;
        AppendUtf8(lowered, c);
    }
    lowered += ' ';
    const auto of = [&](const std::string& code) {
        return std::find_if(std::begin(known), std::end(known), [&](const Abbreviations& a) { return a.language == code; });
    };
    // Without a list of its own a language is read with the English one.
    const auto list = of(language) != std::end(known) ? of(language) : of("en");
    return list->words.find(lowered) != std::string_view::npos;
}

// Whether the full stop after `before` belongs to a word or a number.
bool StopBelongsToWord(std::string_view before, const std::string& language) {
    size_t start = before.size();
    while (start > 0 && !IsSpace(before[start - 1]) && before[start - 1] != '(') --start;
    const std::string_view word = before.substr(start);
    if (word.empty()) return false;

    size_t used = 0;
    const char32_t first = DecodeUtf8(word, 0, used);
    const bool syllable = first >= 0xAC00 && first <= 0xD7A3;       // Korean: "네." is a whole answer
    if (IsLetter(first) && !syllable && used == word.size()) return true;

    const bool number = std::all_of(word.begin(), word.end(),
                                    [](char c) { return IsDigit(static_cast<unsigned char>(c)); });
    if (number) {
        // "1. Milch" in a list; and "am 3. Mai", which German writes so. The
        // others that do go on in a small letter: "3. května".
        const bool firstWord = std::all_of(before.begin(), before.begin() + static_cast<long>(start), IsSpace);
        return firstWord || (language == "de" && word.size() <= 2);
    }
    return IsAbbreviation(word, language);
}

// The bytes of a closing quote or bracket at `at`; 0 when there is none.
size_t CloserAt(std::string_view text, size_t at) {
    static constexpr std::string_view closers[] = {
        "\"", "'", ")", "]", "\u300D", "\u300F", "\uFF09", "\xE2\x80\x9C", "\xE2\x80\x9D", "\xE2\x80\x99", "\xC2\xBB", "\xC2\xAB"};
    for (std::string_view c : closers) if (StartsWith(text.substr(at), c)) return c.size();
    return 0;
}

// Whether the character before `at` is one of Japanese or Chinese.
bool IsEastAsianBefore(std::string_view text, size_t at) {
    size_t start = at - 1;
    while (start > 0 && at - start < 4 && (static_cast<unsigned char>(text[start]) & 0xC0) == 0x80) --start;
    size_t used = 0;
    const char32_t c = DecodeUtf8(text, start, used);
    return start + used == at && c != kInvalidCharacter && (IsEastAsian(c) || IsEastAsianMark(c));
}

// The end of the protected stretch that starts at `at`; `at` when none does.
size_t ProtectedEnd(std::string_view text, size_t at) {
    const std::string_view rest = text.substr(at);
    // Japanese and Chinese put no space before a link, nor after it.
    const bool wordStarts = at == 0 || IsSpace(text[at - 1]) || text[at - 1] == '(' || IsEastAsianBefore(text, at);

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
    if (word.front() != '@' && word.front() != '#') {
        for (size_t i = 0, bytes = 0; i < word.size(); i += bytes) {
            const char32_t inside = DecodeUtf8(word, i, bytes);
            if (inside == kInvalidCharacter || !(IsEastAsian(inside) || IsEastAsianMark(inside))) continue;
            word = word.substr(0, i);
            break;
        }
        if (word.empty()) return at;
    }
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
        bool noSpace = false;                           // a mark that needs no space after it
        while (end < text.size()) {
            if (text[end] == '.') ++end;
            else if (text[end] == '!' || text[end] == '?') { onlyStops = false; ++end; }
            else if (StartsWith(text.substr(end), "\xE2\x80\xA6")) end += 3;    // the ellipsis
            else if (StartsWith(text.substr(end), "\u061F")) { onlyStops = false; end += 2; }     // the Arabic question mark
            else if (StartsWith(text.substr(end), "\u0964")) { noSpace = true; end += 3; }    // Hindi's full stop
            else if (StartsWith(text.substr(end), "\u3002") || StartsWith(text.substr(end), "\uFF61")) { noSpace = true; end += 3; }
            else if (StartsWith(text.substr(end), "\uFF01") || StartsWith(text.substr(end), "\uFF1F")) {
                noSpace = true;
                onlyStops = false;
                end += 3;
            }
            // Greek asks with a semicolon.
            else if (language == "el" && text[end] == ';') { onlyStops = false; ++end; }
            else if (StartsWith(text.substr(end), "\u037E")) { onlyStops = false; end += 2; }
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
        // "来る?7時だよ" has the marks of a keyboard for English.
        if (!noSpace && !onlyStops && next == end && next < text.size()) {
            size_t used = 0;
            const char32_t after = DecodeUtf8(text, next, used);
            noSpace = after != kInvalidCharacter && (IsEastAsian(after) || (IsDigit(after) && at > 0 && IsEastAsianBefore(text, at)));
        }
        // "「本当？」と聞いた" goes on.
        bool ends = (noSpace && !closed) || next > end || next == text.size() || IsLineBreak(text[next]);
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

std::string WriteWideMarks(std::string_view text, bool japanese) {
    std::string result;
    bool wide = false;                  // the character before is one of theirs
    for (size_t at = 0, used = 0; at < text.size(); at += used) {
        const char32_t c = DecodeUtf8(text, at, used);
        size_t next = 0;
        const char32_t after = at + used < text.size() ? DecodeUtf8(text, at + used, next) : U' ';
        const bool beside = wide || (after != kInvalidCharacter && IsEastAsian(after));
        const char* mark = !beside || c == kInvalidCharacter ? nullptr
                         : c == '?' ? "\uFF1F" : c == '!' ? "\uFF01" : c == ',' ? (japanese ? "\u3001" : "\uFF0C")
                         : c == ':' ? "\uFF1A" : c == ';' ? "\uFF1B" : nullptr;
        if (mark) result += mark;
        else result += text.substr(at, used);
        wide = mark || (c != kInvalidCharacter && (IsEastAsian(c) || IsEastAsianMark(c)));
        // "、 " has its space in it.
        if (mark && at + 1 < text.size() && text[at + 1] == ' ') ++at;
    }
    return result;
}

} // namespace UltraAI::Marian

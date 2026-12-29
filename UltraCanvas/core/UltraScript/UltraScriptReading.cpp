// core/UltraScript/UltraScriptReading.cpp
// Words, texts, numbers and signs of a script: see UltraScriptReading.h.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScriptReading.h"
#include "UltraCanvasTextUtils.h"

#include <cctype>
#include <cmath>
#include <set>

namespace UltraCanvas {
namespace UltraScriptReading {

namespace {

bool IsWordStart(char c) {
    const auto u = static_cast<unsigned char>(c);
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u == '_' || u == '$' || u >= 0x80;
}
bool IsDigit(char c) { return c >= '0' && c <= '9'; }

std::string Lower(std::string text) {
    for (char& c : text) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return text;
}
std::string Capital(std::string text) {
    if (!text.empty() && text[0] >= 'a' && text[0] <= 'z') text[0] = static_cast<char>(text[0] - 32);
    return text;
}

// The signs beyond ASCII an English script may use, and what they stand for.
struct Typeset { const char* sign; const char* plain; };
constexpr Typeset kTypeset[] = {
    { "\xE2\x89\xA0", "!=" }, { "\xE2\x89\xA4", "<=" }, { "\xE2\x89\xA5", ">=" }, { "\xC3\x97", "*" }, { "\xC3\xB7", "/" } };
constexpr const char* kContinued = "\xC2\xAC";              // the line goes on in the next one
constexpr const char* kApostrophe = "\xE2\x80\x99";

} // namespace

// ===== WORDS =====

bool IsForeignWord(const std::string& word) {
    static const std::set<std::string> words = {
        "async", "await", "case", "catch", "class", "default", "delete", "do", "export", "extends", "finally",
        "import", "instanceof", "new", "super", "switch", "this", "throw", "try", "typeof", "undefined", "with", "yield" };
    return words.count(word) > 0;
}

bool IsModernReserved(const std::string& word) {
    const auto& own = UltraScriptParser::Keywords();
    return std::find(own.begin(), own.end(), word) != own.end() || IsForeignWord(word);
}

bool IsEnglishReserved(const std::string& word) {
    const auto& own = UltraScriptParser::Keywords(UltraScriptSyntax::Natural);
    return std::find(own.begin(), own.end(), word) != own.end();
}

std::string JoinWords(const std::vector<std::string>& words, size_t from, size_t to) {
    std::string name;
    for (size_t i = from; i < std::min(to, words.size()); ++i) name += name.empty() ? words[i] : Capital(words[i]);
    return name;
}

std::vector<std::string> SplitWords(const std::string& name) {
    std::vector<std::string> words;
    if (name.empty() || name[0] < 'a' || name[0] > 'z') return { name };
    for (const char c : name) {
        const bool capital = c >= 'A' && c <= 'Z';
        if (!capital && !(c >= 'a' && c <= 'z')) return { name };
        if (capital || words.empty()) words.emplace_back();
        words.back() += capital ? static_cast<char>(c + 32) : c;
    }
    // "SVGData" would come back as "svgData": only what joins to itself.
    for (const auto& w : words) if (w.size() < 2) return { name };
    return JoinWords(words) == name ? words : std::vector<std::string>{ name };
}

std::vector<std::string> EndingCommands(const Node& n) {
    const size_t values = n.kind == Kind::MemberCall ? 1 : 0;
    if (!n.flag || n.names.empty() || n.children.size() != values + 1 || n.children.back()->kind != Kind::Name) return {};
    const std::string& joint = n.names.front();
    const std::string& word = n.children.back()->text;
    std::vector<std::string> found{ JoinWords({ n.text, joint, word }) };
    if (joint == "to" && (n.text == "bring" || n.text == "send" || n.text == "move" || n.text == "put")) found.push_back(JoinWords({ joint, word }));
    return found;
}

std::string PluralOf(const std::string& noun) {
    const auto endsWith = [&noun](const std::string& tail) {
        return noun.size() > tail.size() && noun.compare(noun.size() - tail.size(), tail.size(), tail) == 0;
    };
    if (endsWith("s") || endsWith("x") || endsWith("ch") || endsWith("sh")) return noun + "es";
    if (endsWith("y") && std::string("aeiou").find(noun[noun.size() - 2]) == std::string::npos) return noun.substr(0, noun.size() - 1) + "ies";
    return noun + "s";
}

// ===== FROM TEXT TO TOKENS =====

Lexer::Lexer(const std::string& source, bool isEnglish) : text(source), english(isEnglish) {
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) at = lineStart = 3;   // a byte order mark
}

bool Lexer::Run(std::vector<Token>& out) {
    int brackets = 0;
    while (true) {
        const size_t before = at;
        if (!SkipSpace()) return false;
        Token token;
        token.line = line;
        token.column = ColumnAt(at);
        token.newLine = newLine;
        token.spaced = newLine || at > before;
        newLine = false;
        const bool end = at >= text.size();
        blank = false;
        if (english && token.newLine && brackets == 0 && !out.empty() && out.back().kind != TokenKind::Line) {
            Token stop;
            stop.kind = TokenKind::Line;
            stop.line = out.back().line;
            stop.column = out.back().column;
            out.push_back(std::move(stop));
        }
        if (end) { out.push_back(token); return true; }
        const char c = text[at];
        bool ok = true;
        const bool typeset = english && std::any_of(std::begin(kTypeset), std::end(kTypeset), [this](const Typeset& t) { return text.compare(at, std::char_traits<char>::length(t.sign), t.sign) == 0; });
        if (english && c == '|') ok = ReadQuotedWord(token);
        else if (english && IsPossessive()) { token.kind = TokenKind::Sign; token.text = "'s"; at += text[at] == '\'' ? 2 : 4; }
        else if (IsWordStart(c) && !typeset) ok = ReadWord(token);
        else if (IsDigit(c) || (c == '.' && at + 1 < text.size() && IsDigit(text[at + 1]))) ok = ReadNumber(token);
        else if (c == '"' || (c == '\'' && !english)) ok = ReadText(token);
        else ok = ReadSign(token);
        if (!ok) return false;
        if (token.kind == TokenKind::Sign) {
            if (token.text == "(" || token.text == "[" || token.text == "{") ++brackets;
            else if ((token.text == ")" || token.text == "]" || token.text == "}") && brackets > 0) --brackets;
        }
        out.push_back(std::move(token));
    }
}

int Lexer::ColumnAt(size_t position) const {
    return static_cast<int>(UltraScriptTextLength(text.substr(lineStart, position - lineStart))) + 1;
}

bool Lexer::Fail(const std::string& message, size_t position) {
    error = message;
    errorLine = line;
    errorColumn = ColumnAt(position);
    return false;
}

// sun's, sun\xE2\x80\x99s - right behind a word or a bracket.
bool Lexer::IsPossessive() const {
    const size_t mark = text[at] == '\'' ? 1 : text.compare(at, 3, kApostrophe) == 0 ? 3 : 0;
    if (mark == 0 || at == 0 || at + mark >= text.size() || text[at + mark] != 's') return false;
    const char before = text[at - 1];
    if (!IsWordStart(before) && !IsDigit(before) && before != ')' && before != '"' && before != '|') return false;
    const size_t behind = at + mark + 1;
    return behind >= text.size() || (!IsWordStart(text[behind]) && !IsDigit(text[behind]));
}

void Lexer::LineComment(size_t marker) {
    blank = false;
    UltraScriptComment comment;
    comment.line = line;
    comment.alone = newLine;
    at += marker;
    const size_t start = at;
    while (at < text.size() && text[at] != '\n') ++at;
    comment.text = text.substr(start, at - start);
    if (!comment.text.empty() && comment.text.back() == '\r') comment.text.pop_back();
    comments.push_back(std::move(comment));
}

// `at` on the opening marker, two characters long as the closing one.
bool Lexer::BlockComment(const char* close) {
    const size_t start = at;
    const int startLine = line, startColumn = ColumnAt(at);
    const size_t end = text.find(close, at + 2);
    if (end == std::string::npos) {
        Fail(std::string("This comment is not closed with ") + close, start);
        errorLine = startLine;
        errorColumn = startColumn;
        return false;
    }
    at += 2;
    blank = false;
    UltraScriptComment part;
    part.line = line;
    part.alone = newLine;
    const auto keep = [this, &part]() {
        // Of a comment over several lines, each line one; without a frame of stars.
        size_t from = part.text.find_first_not_of(" \t\r"), to = part.text.find_last_not_of(" \t\r");
        part.text = from == std::string::npos ? std::string() : " " + part.text.substr(from, to - from + 1);
        if (part.text.compare(0, 3, " * ") == 0) part.text.erase(1, 2);
        else if (part.text == " *") part.text.clear();
        if (!part.text.empty()) comments.push_back(part);
    };
    while (at < end) {
        const char c = text[at++];
        if (c != '\n') { part.text += c; continue; }
        keep();
        NextLine();
        blank = false;
        part = UltraScriptComment();
        part.line = line;
        part.alone = true;
    }
    keep();
    at = end + 2;
    return true;
}

bool Lexer::SkipSpace() {
    const auto is = [this](const char* sign) { return text.compare(at, std::char_traits<char>::length(sign), sign) == 0; };
    while (at < text.size()) {
        const char c = text[at];
        if (c == '\n') { ++at; NextLine(); }
        else if (c == ' ' || c == '\t' || c == '\r') ++at;
        else if (is("\xC2\xA0")) at += 2;                                  // a no-break space, from a web page
        else if (is("//")) LineComment(2);
        else if (is("/*")) { if (!BlockComment("*/")) return false; }
        else if (english && is("--")) LineComment(2);
        else if (english && c == '#') LineComment(1);
        else if (english && is("(*")) { if (!BlockComment("*)")) return false; }
        else if (english && is(kContinued)) {
            const bool first = newLine;
            at += 2;
            while (at < text.size() && text[at] != '\n') {
                if (text[at] != ' ' && text[at] != '\t' && text[at] != '\r') return Fail("Nothing can follow this sign on its line", at);
                ++at;
            }
            if (at < text.size()) { ++at; NextLine(); newLine = first; }
        } else break;
    }
    return true;
}

bool Lexer::ReadWord(Token& token) {
    const size_t start = at;
    while (at < text.size() && (IsWordStart(text[at]) || IsDigit(text[at]))) {
        if (english && (IsPossessive() || text.compare(at, 2, kContinued) == 0)) break;
        if (english && std::any_of(std::begin(kTypeset), std::end(kTypeset), [this](const Typeset& t) { return text.compare(at, std::char_traits<char>::length(t.sign), t.sign) == 0; })) break;
        ++at;
    }
    token.kind = TokenKind::Word;
    token.text = text.substr(start, at - start);
    // A script pasted from a letter or a web page: its quotes are curly.
    for (const char* curly : { "\xE2\x80\x9C", "\xE2\x80\x9D", "\xE2\x80\x9E", "\xE2\x80\x98", "\xE2\x80\x99" })
        if (token.text.find(curly) != std::string::npos)
            return Fail("These are printer's quotes: write a text in straight quotes, \"like this\"", start);
    // "If", as a telephone writes it at the start of a line.
    if (english && token.text[0] >= 'A' && token.text[0] <= 'Z' && IsEnglishReserved(Lower(token.text))) token.text = Lower(token.text);
    return true;
}

// |end|: a name that is a word of the language.
bool Lexer::ReadQuotedWord(Token& token) {
    const size_t start = at++;
    while (at < text.size() && text[at] != '|' && (IsWordStart(text[at]) || IsDigit(text[at]))) token.text += text[at++];
    if (at >= text.size() || text[at] != '|' || token.text.empty() || IsDigit(token.text[0]))
        return Fail("Between | and | stands one name, like |end|", start);
    ++at;
    token.kind = TokenKind::Word;
    token.quoted = true;
    return true;
}

bool Lexer::ReadNumber(Token& token) {
    const size_t start = at;
    token.kind = TokenKind::Number;
    if (text[at] == '0' && at + 1 < text.size() && (text[at + 1] == 'x' || text[at + 1] == 'X')) {
        at += 2;
        int64_t v = 0;
        int digits = 0;
        for (; at < text.size(); ++at, ++digits) {
            const char c = text[at];
            const int d = IsDigit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) break;
            if (digits < 15) v = v * 16 + d;
        }
        if (digits == 0 || digits > 15) return Fail("This is not a hexadecimal number", start);
        token.value = UltraScriptValue(v);
    } else {
        bool real = false;
        while (at < text.size() && IsDigit(text[at])) ++at;
        if (at + 1 < text.size() && text[at] == '.' && IsDigit(text[at + 1])) {
            real = true;
            ++at;
            while (at < text.size() && IsDigit(text[at])) ++at;
        }
        if (at < text.size() && (text[at] == 'e' || text[at] == 'E')) {
            size_t p = at + 1;
            if (p < text.size() && (text[p] == '+' || text[p] == '-')) ++p;
            if (p < text.size() && IsDigit(text[p])) {
                real = true;
                while (p < text.size() && IsDigit(text[p])) ++p;
                at = p;
            }
        }
        double v = 0;
        const std::string digits = text.substr(start, at - start);
        if (!TryParseFloat(digits, v) || !std::isfinite(v)) return Fail("This number is too large", start);
        if (!real && std::fabs(v) < 9.0e15) token.value = UltraScriptValue(static_cast<int64_t>(v));
        else token.value = UltraScriptValue(v);
    }
    token.text = text.substr(start, at - start);
    // "10mm" is 10 mm in an English script.
    if (!english && at < text.size() && IsWordStart(text[at])) {
        size_t end = at;
        while (end < text.size() && (IsWordStart(text[end]) || IsDigit(text[end]))) ++end;
        const std::string unit = text.substr(at, end - at);
        return Fail("A number cannot run on into \"" + unit + "\": write " + unit + "(" + token.text + ") for a unit", start);
    }
    return true;
}

bool Lexer::ReadText(Token& token) {
    const size_t start = at;
    const char quote = text[at++];
    token.kind = TokenKind::Text;
    while (at < text.size() && text[at] != quote) {
        const char c = text[at];
        if (c == '\n') break;
        if (c != '\\') { token.text += c; ++at; continue; }
        if (++at >= text.size()) break;
        const char e = text[at++];
        switch (e) {
            case 'n': token.text += '\n'; break;
            case 't': token.text += '\t'; break;
            case 'r': token.text += '\r'; break;
            case '\\': case '"': case '\'': token.text += e; break;
            case 'u': if (!ReadCharacterCode(token.text)) return false; break;
            default: return Fail(std::string("\\") + e + " means nothing in a text: write \\\\ for a backslash", at - 2);
        }
    }
    if (at >= text.size() || text[at] != quote) return Fail("This text is not closed with a quote on its line", start);
    ++at;
    return true;
}

// \u20AC or \u{1F600}, `at` behind the u.
bool Lexer::ReadCharacterCode(std::string& out) {
    const size_t start = at - 2;
    const bool braces = at < text.size() && text[at] == '{';
    if (braces) ++at;
    uint32_t code = 0;
    int digits = 0;
    while (at < text.size() && digits < (braces ? 6 : 4) && std::isxdigit(static_cast<unsigned char>(text[at]))) {
        const char c = text[at++];
        code = code * 16 + static_cast<uint32_t>(IsDigit(c) ? c - '0' : (c | 0x20) - 'a' + 10);
        ++digits;
    }
    const bool closed = !braces || (at < text.size() && text[at++] == '}');
    if (digits < (braces ? 1 : 4) || !closed || code > 0x10FFFF || (code >= 0xD800 && code < 0xE000) || code == 0)
        return Fail("This is not a character code: write \\u20AC or \\u{1F600}", start);
    if (code < 0x80) out += static_cast<char>(code);
    else if (code < 0x800) { out += static_cast<char>(0xC0 | (code >> 6)); out += static_cast<char>(0x80 | (code & 0x3F)); }
    else if (code < 0x10000) {
        out += static_cast<char>(0xE0 | (code >> 12));
        out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (code & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (code >> 18));
        out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (code & 0x3F));
    }
    return true;
}

bool Lexer::ReadSign(Token& token) {
    // The longest first.
    static const char* const modern[] = {
        "===", "!==", "=>", "==", "!=", "<=", ">=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "++", "--",
        "+", "-", "*", "/", "%", "=", "<", ">", "!", "(", ")", "[", "]", "{", "}", ".", ",", ";", ":", "?" };
    static const char* const plain[] = {
        "==", "!=", "/=", "<>", "<=", ">=", "&", "+", "-", "*", "/", "%", "=", "<", ">", "(", ")", "[", "]", "{", "}", "," };
    const auto take = [&](const char* sign) {
        const std::string s = sign;
        if (text.compare(at, s.size(), s) != 0) return false;
        token.kind = TokenKind::Sign;
        token.text = s;
        at += s.size();
        return true;
    };
    if (english) {
        for (const auto& t : kTypeset) if (take(t.sign)) { token.text = t.plain; return true; }
        for (const char* sign : plain) {
            if (!take(sign)) continue;
            if (token.text == "/=" || token.text == "<>") token.text = "!=";
            return true;
        }
        switch (text[at]) {
            case ';': return Fail("A line ends a statement here: leave out the ;", at);
            case '.': return Fail("Write \"fill of sun\" or \"sun's fill\" here, without a dot", at);
            case '!': return Fail("Write not here", at);
            case ':': return Fail("A value with named parts is not part of UltraScript", at);
            case '\'': return Fail("Write a text in double quotes, \"like this\"", at);
            default: break;
        }
    } else {
        for (const char* sign : modern) {
            const size_t start = at;
            if (!take(sign)) continue;
            if (token.text == "=>") return Fail("=> is not part of UltraScript: write function name(...) { ... }", start);
            if (token.text == "===") token.text = "==";
            else if (token.text == "!==") token.text = "!=";
            return true;
        }
        if (text[at] == '`') return Fail("Write a text in \"quotes\" and join its parts with +", at);
        if (text[at] == '&' || text[at] == '|') return Fail(std::string("Write ") + text[at] + text[at] + " here", at);
    }
    return Fail(std::string("The character ") + text[at] + " means nothing here", at);
}

// ===== FROM TOKENS TO THE TREE =====

std::string ReaderBase::Shown(const Token& t) {
    switch (t.kind) {
        case TokenKind::End: return "the end of the script";
        case TokenKind::Line: return "the end of the line";
        case TokenKind::Text: return "a text";
        default: return "\"" + t.text + "\"";
    }
}

NodePtr ReaderBase::Fail(const std::string& message, const Token& where) {
    if (!failed) {
        failed = true;
        error = message;
        errorLine = where.line;
        errorColumn = where.column;
    }
    return nullptr;
}

bool ReaderBase::Expect(const char* sign, const std::string& where) {
    if (TakeSign(sign)) return true;
    Fail(std::string("Expected ") + sign + " " + where + ", not " + Shown(Now()), Now());
    return false;
}

NodePtr ReaderBase::Make(Kind kind, const Token& where, std::string text) {
    auto n = std::make_unique<Node>();
    n->kind = kind;
    n->line = n->endLine = where.line;
    n->column = where.column;
    n->text = std::move(text);
    return n;
}

void ReaderBase::Adopt(NodePtr& parent, NodePtr child) {
    if (child) {
        parent->depth = std::max(parent->depth, child->depth + 1);
        if (parent->depth > kMaxTreeDepth && !failed) {
            failed = true;
            error = "This is too deeply nested: split it into several statements";
            errorLine = child->line;
            errorColumn = child->column;
        }
    }
    parent->children.push_back(std::move(child));
}

bool ReaderBase::TooDeep() {
    if (nesting <= kMaxNesting) return false;
    Fail("This is too deeply nested: split it into several statements", Now());
    return true;
}

} // namespace UltraScriptReading
} // namespace UltraCanvas

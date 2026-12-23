// core/UltraScript/UltraScriptParser.cpp
// The Modern syntax of UltraScript: see UltraScriptParser.h.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptParser.h"
#include "UltraCanvasTextUtils.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>

namespace UltraCanvas {

namespace {

using Node = UltraScriptNode;
using Kind = UltraScriptNodeKind;
using NodePtr = std::unique_ptr<Node>;

// The parser calls itself for every bracket inside a bracket, and the
// executor for every level of the tree: both stay well inside the 1 MB stack
// of a Windows program.
constexpr int kMaxNesting = 60;
constexpr int kMaxTreeDepth = 250;

enum class TokenKind { End, Word, Text, Number, Sign };

struct Token {
    TokenKind kind = TokenKind::End;
    std::string text;            // a word, a sign, or the text between the quotes
    UltraScriptValue value;      // of a Number
    int line = 1, column = 1;
    bool newLine = false;        // the first of its line
};

bool IsWordStart(char c) {
    const auto u = static_cast<unsigned char>(c);
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u == '_' || u == '$' || u >= 0x80;
}
bool IsDigit(char c) { return c >= '0' && c <= '9'; }

// Words of JavaScript that are not part of UltraScript. Reserved, so that a
// script that uses one is told so in place of a puzzling "Expected ;".
const std::set<std::string>& ForeignWords() {
    static const std::set<std::string> words = {
        "async", "await", "case", "catch", "class", "default", "delete", "do", "export", "extends", "finally",
        "import", "instanceof", "new", "super", "switch", "this", "throw", "try", "typeof", "undefined", "with", "yield" };
    return words;
}

bool IsReserved(const std::string& word) {
    const auto& own = UltraScriptParser::Keywords();
    return std::find(own.begin(), own.end(), word) != own.end() || ForeignWords().count(word) > 0;
}

// ===== FROM TEXT TO TOKENS =====

class Lexer {
public:
    explicit Lexer(const std::string& source) : text(source) {
        if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) at = lineStart = 3;   // a byte order mark
    }

    bool Run(std::vector<Token>& out) {
        while (true) {
            if (!SkipSpace()) return false;
            Token token;
            token.line = line;
            token.column = ColumnAt(at);
            token.newLine = newLine;
            newLine = false;
            if (at >= text.size()) { out.push_back(token); return true; }
            const char c = text[at];
            bool ok = true;
            if (IsWordStart(c)) ok = ReadWord(token);
            else if (IsDigit(c) || (c == '.' && at + 1 < text.size() && IsDigit(text[at + 1]))) ok = ReadNumber(token);
            else if (c == '"' || c == '\'') ok = ReadText(token);
            else ok = ReadSign(token);
            if (!ok) return false;
            out.push_back(std::move(token));
        }
    }

    std::string error;
    int errorLine = 0, errorColumn = 0;

private:
    int ColumnAt(size_t position) const {
        return static_cast<int>(UltraScriptTextLength(text.substr(lineStart, position - lineStart))) + 1;
    }

    bool Fail(const std::string& message, size_t position) {
        error = message;
        errorLine = line;
        errorColumn = ColumnAt(position);
        return false;
    }

    void NextLine() { ++line; lineStart = at; newLine = true; }

    bool SkipSpace() {
        while (at < text.size()) {
            const char c = text[at];
            if (c == '\n') { ++at; NextLine(); }
            else if (c == ' ' || c == '\t' || c == '\r') ++at;
            else if (text.compare(at, 2, "\xC2\xA0") == 0) at += 2;        // a no-break space, from a web page
            else if (text.compare(at, 2, "//") == 0) { while (at < text.size() && text[at] != '\n') ++at; }
            else if (text.compare(at, 2, "/*") == 0) {
                const size_t start = at;
                const int startLine = line, startColumn = ColumnAt(at);
                const size_t end = text.find("*/", at + 2);
                if (end == std::string::npos) {
                    Fail("This comment is not closed with */", start);
                    errorLine = startLine;
                    errorColumn = startColumn;
                    return false;
                }
                while (at < end) { if (text[at++] == '\n') NextLine(); }
                at = end + 2;
            } else break;
        }
        return true;
    }

    bool ReadWord(Token& token) {
        const size_t start = at;
        while (at < text.size() && (IsWordStart(text[at]) || IsDigit(text[at]))) ++at;
        token.kind = TokenKind::Word;
        token.text = text.substr(start, at - start);
        // A script pasted from a letter or a web page: its quotes are curly.
        for (const char* curly : { "\xE2\x80\x9C", "\xE2\x80\x9D", "\xE2\x80\x9E", "\xE2\x80\x98", "\xE2\x80\x99" })
            if (token.text.find(curly) != std::string::npos)
                return Fail("These are printer's quotes: write a text in straight quotes, \"like this\"", start);
        return true;
    }

    bool ReadNumber(Token& token) {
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
        if (at < text.size() && IsWordStart(text[at])) {
            size_t end = at;
            while (end < text.size() && (IsWordStart(text[end]) || IsDigit(text[end]))) ++end;
            const std::string unit = text.substr(at, end - at);
            return Fail("A number cannot run on into \"" + unit + "\": write " + unit + "(" + token.text + ") for a unit", start);
        }
        return true;
    }

    bool ReadText(Token& token) {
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
    bool ReadCharacterCode(std::string& out) {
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

    bool ReadSign(Token& token) {
        // The longest first.
        static const char* const signs[] = {
            "===", "!==", "=>", "==", "!=", "<=", ">=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "++", "--",
            "+", "-", "*", "/", "%", "=", "<", ">", "!", "(", ")", "[", "]", "{", "}", ".", ",", ";", ":", "?" };
        for (const char* sign : signs) {
            const std::string s = sign;
            if (text.compare(at, s.size(), s) != 0) continue;
            if (s == "=>") return Fail("=> is not part of UltraScript: write function name(...) { ... }", at);
            token.kind = TokenKind::Sign;
            token.text = s == "===" ? "==" : s == "!==" ? "!=" : s;
            at += s.size();
            return true;
        }
        if (text[at] == '`') return Fail("Write a text in \"quotes\" and join its parts with +", at);
        if (text[at] == '&' || text[at] == '|') return Fail(std::string("Write ") + text[at] + text[at] + " here", at);
        return Fail(std::string("The character ") + text[at] + " means nothing here", at);
    }

    std::string text;
    size_t at = 0, lineStart = 0;
    int line = 1;
    bool newLine = true;
};

// ===== FROM TOKENS TO THE TREE =====

class ModernParser {
public:
    explicit ModernParser(std::vector<Token> list) : tokens(std::move(list)) {}

    NodePtr Program() {
        auto body = Make(Kind::Block, Now());
        while (!failed && Now().kind != TokenKind::End) {
            if (auto s = Statement(true)) Adopt(body, std::move(s));
        }
        if (failed) return nullptr;
        return body;
    }

    std::string error;
    int errorLine = 0, errorColumn = 0;

private:
    // ----- tokens -----
    const Token& Now() const { return tokens[at]; }
    const Token& After() const { return tokens[std::min(at + 1, tokens.size() - 1)]; }
    bool IsSign(const char* s) const { return Now().kind == TokenKind::Sign && Now().text == s; }
    bool IsWord(const char* s) const { return Now().kind == TokenKind::Word && Now().text == s; }
    void Next() { if (at + 1 < tokens.size()) ++at; }
    bool TakeSign(const char* s) { if (!IsSign(s)) return false; Next(); return true; }
    bool TakeWord(const char* s) { if (!IsWord(s)) return false; Next(); return true; }

    static std::string Shown(const Token& t) {
        switch (t.kind) {
            case TokenKind::End: return "the end of the script";
            case TokenKind::Text: return "a text";
            default: return "\"" + t.text + "\"";
        }
    }

    NodePtr Fail(const std::string& message, const Token& where) {
        if (!failed) {
            failed = true;
            error = message;
            errorLine = where.line;
            errorColumn = where.column;
        }
        return nullptr;
    }

    bool Expect(const char* sign, const std::string& where) {
        if (TakeSign(sign)) return true;
        Fail(std::string("Expected ") + sign + " " + where + ", not " + Shown(Now()), Now());
        return false;
    }

    // ----- nodes -----
    static NodePtr Make(Kind kind, const Token& where, std::string text = std::string()) {
        auto n = std::make_unique<Node>();
        n->kind = kind;
        n->line = where.line;
        n->column = where.column;
        n->text = std::move(text);
        return n;
    }

    // Puts `child` (or a null, for a part left out) under `parent`.
    void Adopt(NodePtr& parent, NodePtr child) {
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

    struct Level {
        explicit Level(ModernParser& p) : parser(p) { ++parser.nesting; }
        ~Level() { --parser.nesting; }
        ModernParser& parser;
    };
    bool TooDeep() {
        if (nesting <= kMaxNesting) return false;
        Fail("This is too deeply nested: split it into several statements", Now());
        return true;
    }

    // A name a script gives: a variable, a function, a parameter.
    bool NewName(std::string& out, const char* what) {
        if (Now().kind != TokenKind::Word) {
            Fail(std::string("Expected the name of ") + what + ", not " + Shown(Now()), Now());
            return false;
        }
        if (IsReserved(Now().text)) {
            Fail("\"" + Now().text + "\" is a word of the language and cannot be the name of " + what, Now());
            return false;
        }
        out = Now().text;
        Next();
        return true;
    }

    // ----- statements -----
    // A statement ends at ; or a new line, or where its block ends.
    bool EndStatement() {
        if (failed) return false;
        if (TakeSign(";")) return true;
        if (Now().newLine || IsSign("}") || Now().kind == TokenKind::End) return true;
        if (IsSign("=")) Fail("Only a variable, a property or an item of a list can be set", Now());
        else Fail("Expected ; or a new line, not " + Shown(Now()), Now());
        return false;
    }

    NodePtr Statement(bool topLevel) {
        Level level(*this);
        if (TooDeep()) return nullptr;
        const Token& start = Now();
        if (TakeSign(";")) return nullptr;                       // an empty statement
        if (IsSign("{")) return BlockOf("");
        if (start.kind == TokenKind::Word) {
            if (IsWord("let") || IsWord("var") || IsWord("const")) {
                auto d = Declaration();
                return d && EndStatement() ? std::move(d) : nullptr;
            }
            if (IsWord("function")) {
                if (!topLevel) return Fail("Write a function at the top level of the script, not inside { }", start);
                return FunctionOf();
            }
            if (IsWord("if")) return IfOf();
            if (IsWord("else")) return Fail("This else has no if in front of it", start);
            if (IsWord("while")) return WhileOf();
            if (IsWord("for")) return ForOf();
            if (IsWord("break") || IsWord("continue")) {
                if (loops == 0) return Fail("\"" + start.text + "\" belongs inside a loop", start);
                auto n = Make(start.text == "break" ? Kind::Break : Kind::Continue, start);
                Next();
                return EndStatement() ? std::move(n) : nullptr;
            }
            if (IsWord("return")) {
                auto n = Make(Kind::Return, start);
                Next();
                const bool bare = IsSign(";") || IsSign("}") || Now().newLine || Now().kind == TokenKind::End;
                Adopt(n, bare ? nullptr : Expression());
                return EndStatement() ? std::move(n) : nullptr;
            }
        }
        auto e = Expression();
        return EndStatement() ? std::move(e) : nullptr;
    }

    // { ... }. `whose` completes "Expected { ", for the message.
    NodePtr BlockOf(const std::string& whose) {
        auto block = Make(Kind::Block, Now());
        const Token open = Now();
        if (!Expect("{", whose)) return nullptr;
        while (!failed && !IsSign("}")) {
            if (Now().kind == TokenKind::End) return Fail("The { of line " + std::to_string(open.line) + " is not closed with }", open);
            if (auto s = Statement(false)) Adopt(block, std::move(s));
        }
        if (failed) return nullptr;
        Next();
        return block;
    }

    // The body of an if or a loop: a block, or a single statement.
    NodePtr BodyOf(const char* whose) {
        if (IsSign("{")) return BlockOf(whose);
        if (IsWord("let") || IsWord("var") || IsWord("const"))
            return Fail(std::string("Put this in { }: alone behind ") + whose + " nothing could use the variable", Now());
        auto block = Make(Kind::Block, Now());
        if (auto s = Statement(false)) Adopt(block, std::move(s));
        return failed ? nullptr : std::move(block);
    }

    // let a = 1, b
    NodePtr Declaration() {
        const Token word = Now();
        const bool constant = word.text == "const";
        Next();
        auto several = Make(Kind::Several, word);
        do {
            auto d = Make(Kind::Declare, Now());
            d->flag = constant;
            d->names.push_back(word.text);
            if (!NewName(d->text, "a variable")) return nullptr;
            NodePtr value;
            if (TakeSign("=")) {
                value = Expression();
                if (failed) return nullptr;
            } else if (constant) {
                return Fail("A const needs its value: const " + d->text + " = ...", Now());
            }
            Adopt(d, std::move(value));
            Adopt(several, std::move(d));
        } while (TakeSign(","));
        if (failed) return nullptr;
        if (several->children.size() == 1) return std::move(several->children.front());
        return several;
    }

    NodePtr FunctionOf() {
        const Token word = Now();
        Next();
        auto f = Make(Kind::Function, word);
        if (!NewName(f->text, "a function") || !Expect("(", "behind the name of the function")) return nullptr;
        while (!IsSign(")")) {
            const Token where = Now();
            std::string name;
            if (!NewName(name, "a parameter")) return nullptr;
            if (std::find(f->names.begin(), f->names.end(), name) != f->names.end())
                return Fail("Two parameters are called " + name, where);
            f->names.push_back(name);
            if (IsSign("=")) return Fail("A parameter cannot have a value of its own yet: leave it out and it is null", Now());
            if (!TakeSign(",")) break;
        }
        if (!Expect(")", "behind the parameters")) return nullptr;
        const int outer = loops;
        loops = 0;
        auto body = BlockOf("around the function's statements");
        loops = outer;
        if (failed) return nullptr;
        Adopt(f, std::move(body));
        return failed ? nullptr : std::move(f);
    }

    NodePtr Condition(const char* whose) {
        if (!Expect("(", std::string("behind ") + whose)) return nullptr;
        const Token start = Now();
        auto c = Expression();
        if (failed) return nullptr;
        if (c->kind == Kind::Assign && c->text == "=") return Fail("Write == to compare: = sets a value", start);
        return Expect(")", std::string("behind the condition of ") + whose) ? std::move(c) : nullptr;
    }

    NodePtr IfOf() {
        auto n = Make(Kind::If, Now());
        Next();
        Adopt(n, Condition("if"));
        if (failed) return nullptr;
        Adopt(n, BodyOf("if"));
        if (failed) return nullptr;
        NodePtr other;
        if (TakeWord("else")) other = IsWord("if") ? Statement(false) : BodyOf("else");
        if (failed) return nullptr;
        Adopt(n, std::move(other));
        return failed ? nullptr : std::move(n);
    }

    NodePtr LoopBody(const char* whose) {
        ++loops;
        auto body = BodyOf(whose);
        --loops;
        return body;
    }

    NodePtr WhileOf() {
        auto n = Make(Kind::While, Now());
        Next();
        Adopt(n, Condition("while"));
        if (failed) return nullptr;
        Adopt(n, LoopBody("while"));
        return failed ? nullptr : std::move(n);
    }

    NodePtr ForOf() {
        const Token word = Now();
        Next();
        if (!Expect("(", "behind for")) return nullptr;
        // for (x in list), for (let x of list)
        const bool declared = IsWord("let") || IsWord("var") || IsWord("const");
        const size_t nameAt = declared ? at + 1 : at;
        const Token& behind = tokens[std::min(nameAt + 1, tokens.size() - 1)];
        if (tokens[std::min(nameAt, tokens.size() - 1)].kind == TokenKind::Word && behind.kind == TokenKind::Word &&
            (behind.text == "in" || behind.text == "of")) {
            auto n = Make(Kind::ForEach, word);
            if (declared) Next();
            if (!NewName(n->text, "a variable")) return nullptr;
            Next();                                              // in, of
            Adopt(n, Expression());
            if (failed || !Expect(")", "behind the list of for")) return nullptr;
            Adopt(n, LoopBody("for"));
            return failed ? nullptr : std::move(n);
        }
        auto n = Make(Kind::For, word);
        NodePtr start, condition, step;
        if (!IsSign(";")) start = declared ? Declaration() : Expression();
        if (failed || !Expect(";", "behind the start of for")) return nullptr;
        if (!IsSign(";")) condition = Expression();
        if (failed || !Expect(";", "behind the condition of for")) return nullptr;
        if (!IsSign(")")) step = Expression();
        if (failed || !Expect(")", "behind for")) return nullptr;
        Adopt(n, std::move(start));
        Adopt(n, std::move(condition));
        Adopt(n, std::move(step));
        Adopt(n, LoopBody("for"));
        return failed ? nullptr : std::move(n);
    }

    // ----- expressions -----
    NodePtr Expression() {
        Level level(*this);
        if (TooDeep()) return nullptr;
        const Token start = Now();
        auto left = ChoiceOf();
        if (failed || Now().kind != TokenKind::Sign) return failed ? nullptr : std::move(left);
        const std::string sign = Now().text;
        if (sign != "=" && sign != "+=" && sign != "-=" && sign != "*=" && sign != "/=" && sign != "%=") return left;
        if (!CanBeSet(*left)) return Fail("Only a variable, a property or an item of a list can be set", start);
        auto n = Make(Kind::Assign, Now(), sign);
        Next();
        Adopt(n, std::move(left));
        Adopt(n, Expression());                                  // a = b = 1
        return failed ? nullptr : std::move(n);
    }

    static bool CanBeSet(const Node& n) { return n.kind == Kind::Name || n.kind == Kind::Member || n.kind == Kind::Index; }

    NodePtr ChoiceOf() {
        auto condition = BinaryOf(0);
        if (failed || !IsSign("?")) return failed ? nullptr : std::move(condition);
        auto n = Make(Kind::Choice, Now());
        Next();
        Adopt(n, std::move(condition));
        Adopt(n, Expression());
        if (failed || !Expect(":", "in a ? b : c")) return nullptr;
        Adopt(n, Expression());
        return failed ? nullptr : std::move(n);
    }

    static int Strength(const Token& t) {
        if (t.kind != TokenKind::Sign) return -1;
        const std::string& s = t.text;
        if (s == "||") return 1;
        if (s == "&&") return 2;
        if (s == "==" || s == "!=") return 3;
        if (s == "<" || s == ">" || s == "<=" || s == ">=") return 4;
        if (s == "+" || s == "-") return 5;
        if (s == "*" || s == "/" || s == "%") return 6;
        return -1;
    }

    NodePtr BinaryOf(int weakest) {
        auto left = UnaryOf();
        while (!failed) {
            const int strength = Strength(Now());
            if (strength < 0 || strength < weakest) return left;
            auto n = Make(strength <= 2 ? Kind::Logical : Kind::Binary, Now(), Now().text);
            Next();
            Adopt(n, std::move(left));
            Adopt(n, BinaryOf(strength + 1));
            left = std::move(n);
        }
        return nullptr;
    }

    NodePtr UnaryOf() {
        if (IsSign("-") || IsSign("!") || IsSign("+")) {
            Level level(*this);
            if (TooDeep()) return nullptr;
            auto n = Make(Kind::Unary, Now(), Now().text);
            Next();
            Adopt(n, UnaryOf());
            return failed ? nullptr : std::move(n);
        }
        if (IsSign("++") || IsSign("--")) {
            auto n = Make(Kind::Step, Now(), Now().text);
            n->flag = true;
            Next();
            const Token start = Now();
            auto target = Postfix();
            if (failed) return nullptr;
            if (!CanBeSet(*target)) return Fail("Only a variable, a property or an item of a list can be set", start);
            Adopt(n, std::move(target));
            return n;
        }
        auto e = Postfix();
        if (failed || (!IsSign("++") && !IsSign("--")) || Now().newLine) return failed ? nullptr : std::move(e);
        if (!CanBeSet(*e)) return Fail("Only a variable, a property or an item of a list can be set", Now());
        auto n = Make(Kind::Step, Now(), Now().text);
        Next();
        Adopt(n, std::move(e));
        return failed ? nullptr : std::move(n);
    }

    // `(` was taken: the arguments and the `)`.
    bool Arguments(NodePtr& call) {
        while (!IsSign(")")) {
            Adopt(call, Expression());
            if (failed) return false;
            if (!TakeSign(",")) break;
        }
        return Expect(")", "behind the arguments");
    }

    NodePtr Postfix() {
        auto e = Primary();
        while (!failed) {
            if (IsSign(".")) {
                Next();
                const Token name = Now();
                if (name.kind != TokenKind::Word) return Fail("Expected the name of a property or a command behind the dot, not " + Shown(name), name);
                Next();
                if (IsSign("(") && !Now().newLine) {
                    auto n = Make(Kind::MemberCall, name, name.text);
                    Next();
                    Adopt(n, std::move(e));
                    if (failed || !Arguments(n)) return nullptr;
                    e = std::move(n);
                } else {
                    auto n = Make(Kind::Member, name, name.text);
                    Adopt(n, std::move(e));
                    e = std::move(n);
                }
            } else if (IsSign("[") && !Now().newLine) {
                auto n = Make(Kind::Index, Now());
                Next();
                Adopt(n, std::move(e));
                Adopt(n, Expression());
                if (failed || !Expect("]", "behind the number of the item")) return nullptr;
                e = std::move(n);
            } else if (IsSign("(") && !Now().newLine) {
                if (e->kind != Kind::Name) return Fail("Only a function or a command can be called", Now());
                auto n = Make(Kind::Call, Now(), e->text);
                n->line = e->line;
                n->column = e->column;
                Next();
                if (!Arguments(n)) return nullptr;
                e = std::move(n);
            } else return e;
        }
        return nullptr;
    }

    NodePtr Primary() {
        const Token t = Now();
        switch (t.kind) {
            case TokenKind::Number: {
                Next();
                auto n = Make(Kind::Literal, t);
                n->value = t.value;
                return n;
            }
            case TokenKind::Text: {
                Next();
                auto n = Make(Kind::Literal, t);
                n->value = UltraScriptValue(t.text);
                return n;
            }
            case TokenKind::Word: {
                if (t.text == "true" || t.text == "false" || t.text == "null") {
                    Next();
                    auto n = Make(Kind::Literal, t);
                    if (t.text != "null") n->value = UltraScriptValue(t.text == "true");
                    return n;
                }
                if (t.text == "undefined") return Fail("Write null for \"nothing\"", t);
                if (t.text == "typeof") return Fail("Write typeOf(value) for the type of a value", t);
                if (t.text == "new") return Fail("Leave out new: write the name of the function alone", t);
                if (ForeignWords().count(t.text)) return Fail("\"" + t.text + "\" is not part of UltraScript", t);
                if (IsReserved(t.text)) return Fail("Expected a value, not the word \"" + t.text + "\"", t);
                Next();
                return Make(Kind::Name, t, t.text);
            }
            case TokenKind::Sign:
                if (TakeSign("(")) {
                    auto e = Expression();
                    if (failed || !Expect(")", "to close the bracket")) return nullptr;
                    return e;
                }
                if (TakeSign("[")) {
                    auto n = Make(Kind::ListOf, t);
                    while (!IsSign("]")) {
                        Adopt(n, Expression());
                        if (failed) return nullptr;
                        if (!TakeSign(",")) break;
                    }
                    return Expect("]", "behind the items of the list") ? std::move(n) : nullptr;
                }
                if (IsSign("{")) return Fail("{ } holds statements here: a value with named parts is not part of UltraScript", t);
                break;
            case TokenKind::End: break;
        }
        return Fail("Expected a value, not " + Shown(t), t);
    }

    std::vector<Token> tokens;
    size_t at = 0;
    int nesting = 0;
    int loops = 0;
    bool failed = false;
};

} // namespace

const std::vector<std::string>& UltraScriptParser::Keywords() {
    static const std::vector<std::string> words = {
        "break", "const", "continue", "else", "false", "for", "function", "if", "in", "let", "null", "return",
        "true", "var", "while" };
    return words;
}

UltraScriptProgram UltraScriptParser::Parse(const std::string& script, UltraScriptSyntax syntax) {
    UltraScriptProgram program;
    if (syntax != UltraScriptSyntax::Modern) {
        program.errorMessage = "Only the Modern syntax can be read so far, not Natural or Classic";
        return program;
    }
    if (!IsWellFormedUtf8(script)) {
        program.errorMessage = "This is not a script: its characters are not UTF-8 text";
        return program;
    }
    Lexer lexer(script);
    std::vector<Token> tokens;
    if (!lexer.Run(tokens)) {
        program.errorMessage = lexer.error;
        program.errorLine = lexer.errorLine;
        program.errorColumn = lexer.errorColumn;
        return program;
    }
    ModernParser parser(std::move(tokens));
    program.body = parser.Program();
    program.success = program.body != nullptr;
    if (!program.success) {
        program.errorMessage = parser.error;
        program.errorLine = parser.errorLine;
        program.errorColumn = parser.errorColumn;
    }
    return program;
}

} // namespace UltraCanvas

// core/UltraScript/UltraScriptReading.h
// What the readers of UltraScript's syntaxes share - the Modern one
// (UltraScriptParser.cpp) and the one of Natural and Classic
// (UltraScriptEnglish.cpp): words, texts, numbers and signs out of the text,
// and the making of nodes. Internal to UltraScript.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraScript/UltraScriptParser.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {
namespace UltraScriptReading {

using Node = UltraScriptNode;
using Kind = UltraScriptNodeKind;
using NodePtr = std::unique_ptr<Node>;

// The readers call themselves for every bracket inside a bracket, and the
// executor for every level of the tree: both stay well inside the 1 MB stack
// of a Windows program.
constexpr int kMaxNesting = 60;
constexpr int kMaxTreeDepth = 250;

enum class TokenKind { End, Line, Word, Text, Number, Sign };

struct Token {
    TokenKind kind = TokenKind::End;
    std::string text;            // a word, a sign, or the text between the quotes
    UltraScriptValue value;      // of a Number
    int line = 1, column = 1;
    bool newLine = false;        // the first of its line
    bool spaced = false;         // white space in front of it, or the line's start
    bool quoted = false;         // a |word| of an English script: a name whatever it is
};

// ===== FROM TEXT TO TOKENS =====
class Lexer {
public:
    // `english`: the signs and comments of Natural and Classic, and a Line
    // token wherever a line ends outside brackets.
    Lexer(const std::string& source, bool english);
    bool Run(std::vector<Token>& out);

    std::string error;
    int errorLine = 0, errorColumn = 0;
    std::vector<UltraScriptComment> comments;
    std::vector<int> emptyLines;

private:
    int ColumnAt(size_t position) const;
    bool Fail(const std::string& message, size_t position);
    void NextLine() { if (blank) emptyLines.push_back(line); ++line; lineStart = at; newLine = blank = true; }
    bool SkipSpace();
    void LineComment(size_t marker);
    bool BlockComment(const char* close);
    bool ReadWord(Token& token);
    bool ReadQuotedWord(Token& token);
    bool ReadNumber(Token& token);
    bool ReadText(Token& token);
    bool ReadCharacterCode(std::string& out);
    bool ReadSign(Token& token);
    bool IsPossessive() const;

    std::string text;
    size_t at = 0, lineStart = 0;
    int line = 1;
    bool newLine = true;
    bool blank = true;                       // nothing on this line yet, not even a comment
    bool english = false;
};

// Words other languages have there: refused by name, not misread.
bool IsForeignWord(const std::string& word);
bool IsModernReserved(const std::string& word);
// A word with a meaning in Natural and Classic: a name has to be |quoted|.
bool IsEnglishReserved(const std::string& word);

// "line", "width": lineWidth.
std::string JoinWords(const std::vector<std::string>& words, size_t from = 0, size_t to = std::string::npos);
// lineWidth: "line", "width". A word that is no such name stays one.
std::vector<std::string> SplitWords(const std::string& name);
// "bring sun to front", "convert sun to path": the commands without values
// this can be - toFront, convertToPath. Empty for a sentence that ends in more
// than one plain word.
std::vector<std::string> EndingCommands(const Node& sentence);
// "shape": "shapes".
std::string PluralOf(const std::string& noun);

// ===== FROM TOKENS TO THE TREE =====
class ReaderBase {
public:
    explicit ReaderBase(std::vector<Token> list) : tokens(std::move(list)) {}
    virtual ~ReaderBase() = default;
    virtual NodePtr Program() = 0;

    std::string error;
    int errorLine = 0, errorColumn = 0;

protected:
    // ----- tokens -----
    const Token& Now() const { return tokens[at]; }
    const Token& After(size_t n = 1) const { return tokens[std::min(at + n, tokens.size() - 1)]; }
    bool IsSign(const char* s) const { return Now().kind == TokenKind::Sign && Now().text == s; }
    bool IsWord(const char* s) const { return Now().kind == TokenKind::Word && !Now().quoted && Now().text == s; }
    void Next() { if (at + 1 < tokens.size()) ++at; }
    bool TakeSign(const char* s) { if (!IsSign(s)) return false; Next(); return true; }
    bool TakeWord(const char* s) { if (!IsWord(s)) return false; Next(); return true; }
    int LastLine() const { return tokens[at > 0 ? at - 1 : 0].line; }
    static std::string Shown(const Token& t);

    NodePtr Fail(const std::string& message, const Token& where);
    bool Expect(const char* sign, const std::string& where);

    // ----- nodes -----
    static NodePtr Make(Kind kind, const Token& where, std::string text = std::string());
    // Puts `child` (or a null, for a part left out) under `parent`.
    void Adopt(NodePtr& parent, NodePtr child);

    struct Level {
        explicit Level(ReaderBase& r) : reader(r) { ++reader.nesting; }
        ~Level() { --reader.nesting; }
        ReaderBase& reader;
    };
    bool TooDeep();

    static bool CanBeSet(const Node& n) { return n.kind == Kind::Name || n.kind == Kind::Member || n.kind == Kind::Index; }

    std::vector<Token> tokens;
    size_t at = 0;
    int nesting = 0;
    int loops = 0;
    bool failed = false;
};

std::unique_ptr<ReaderBase> ModernReader(std::vector<Token> tokens);
std::unique_ptr<ReaderBase> EnglishReader(std::vector<Token> tokens);

} // namespace UltraScriptReading
} // namespace UltraCanvas

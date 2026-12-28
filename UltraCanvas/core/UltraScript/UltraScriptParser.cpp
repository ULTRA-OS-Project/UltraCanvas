// core/UltraScript/UltraScriptParser.cpp
// The Modern syntax of UltraScript, and what tells a script's syntax: see
// UltraScriptParser.h. Natural and Classic: UltraScriptEnglish.cpp.
// Version: 1.1.0 - Natural and Classic; the words and signs moved to UltraScriptReading
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptParser.h"
#include "UltraCanvasTextUtils.h"
#include "UltraScriptReading.h"

namespace UltraCanvas {

using namespace UltraScriptReading;

namespace {

// ===== FROM TOKENS TO THE TREE =====

class ModernParser : public ReaderBase {
public:
    using ReaderBase::ReaderBase;

    NodePtr Program() override {
        auto body = Make(Kind::Block, Now());
        while (!failed && Now().kind != TokenKind::End) {
            if (auto s = Statement(true)) Adopt(body, std::move(s));
        }
        if (failed) return nullptr;
        body->endLine = Now().line + 1;
        return body;
    }

private:
    // A name a script gives: a variable, a function, a parameter.
    bool NewName(std::string& out, const char* what) {
        if (Now().kind != TokenKind::Word) {
            Fail(std::string("Expected the name of ") + what + ", not " + Shown(Now()), Now());
            return false;
        }
        if (IsModernReserved(Now().text)) {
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
        auto s = StatementOf(topLevel);
        if (s) s->endLine = LastLine();
        return s;
    }

    NodePtr StatementOf(bool topLevel) {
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
        block->endLine = Now().line;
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
        block->endLine = LastLine();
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
                auto n = Make(Kind::Literal, t, t.text);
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
                if (IsForeignWord(t.text)) return Fail("\"" + t.text + "\" is not part of UltraScript", t);
                if (IsModernReserved(t.text)) return Fail("Expected a value, not the word \"" + t.text + "\"", t);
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
            default: break;
        }
        return Fail("Expected a value, not " + Shown(t), t);
    }

};

} // namespace

std::unique_ptr<ReaderBase> UltraScriptReading::ModernReader(std::vector<Token> tokens) {
    return std::make_unique<ModernParser>(std::move(tokens));
}

const std::vector<std::string>& UltraScriptParser::Keywords(UltraScriptSyntax syntax) {
    static const std::vector<std::string> modern = {
        "break", "const", "continue", "else", "false", "for", "function", "if", "in", "let", "null", "return",
        "true", "var", "while" };
    static const std::vector<std::string> english = {
        "about", "and", "around", "as", "at", "by", "contains", "continue", "does", "else", "end", "equals", "exit",
        "false", "for", "from", "get", "global", "if", "in", "into", "is", "it", "its", "local", "me", "mod", "my",
        "next", "not", "null", "of", "on", "onto", "or", "property", "repeat", "return", "set", "tell", "the",
        "then", "through", "thru", "times", "to", "true", "try", "until", "using", "while", "with", "without" };
    return syntax == UltraScriptSyntax::Modern ? modern : english;
}

UltraScriptProgram UltraScriptParser::Parse(const std::string& script, UltraScriptSyntax syntax) {
    UltraScriptProgram program;
    program.syntax = syntax;
    if (!IsWellFormedUtf8(script)) {
        program.errorMessage = "This is not a script: its characters are not UTF-8 text";
        return program;
    }
    const bool english = syntax != UltraScriptSyntax::Modern;
    Lexer lexer(script, english);
    std::vector<Token> tokens;
    if (!lexer.Run(tokens)) {
        program.errorMessage = lexer.error;
        program.errorLine = lexer.errorLine;
        program.errorColumn = lexer.errorColumn;
        return program;
    }
    const auto reader = english ? EnglishReader(std::move(tokens)) : ModernReader(std::move(tokens));
    program.body = reader->Program();
    program.success = program.body != nullptr;
    program.comments = std::move(lexer.comments);
    program.emptyLines = std::move(lexer.emptyLines);
    if (!program.success) {
        program.errorMessage = reader->error;
        program.errorLine = reader->errorLine;
        program.errorColumn = reader->errorColumn;
    }
    return program;
}

const char* UltraScriptSyntaxName(UltraScriptSyntax syntax) {
    switch (syntax) {
        case UltraScriptSyntax::Natural: return "Natural";
        case UltraScriptSyntax::Classic: return "Classic";
        default: return "Modern";
    }
}

UltraScriptSyntax UltraScriptParser::SyntaxOf(const std::string& script, UltraScriptSyntax otherwise) {
    int modern = 0, english = 0;
    bool tells = false;
    for (size_t at = 0; at < script.size();) {
        const size_t end = std::min(script.find('\n', at), script.size());
        std::string line = script.substr(at, end - at);
        at = end + 1;
        const size_t from = line.find_first_not_of(" \t\r"), to = line.find_last_not_of(" \t\r");
        if (from == std::string::npos) continue;
        line = line.substr(from, to - from + 1);
        const std::string first = line.substr(0, line.find_first_of(" \t(;{"));
        const char next = first.size() < line.size() ? line[first.size()] : '\0';
        const bool words = next == ' ' || next == '\t';
        const auto has = [&line](const char* part) { return (line + " ").find(part) != std::string::npos; };
        const char last = line.back();
        if (last == ';' || last == '{' || line[0] == '}' || (words && (first == "let" || first == "const" || first == "var" || first == "function"))) ++modern;
        else if (first == "tell" && words) { ++english; tells = true; }
        else if ((words && (first == "set" || first == "copy") && has(" to ")) || (words && first == "on") || (words && first == "if" && has(" then ")) ||
                 (first == "end" && (words || next == '\0')) || (first == "repeat" && next != '(') || line.compare(0, 3, "-- ") == 0 || line.compare(0, 2, "(*") == 0) ++english;
    }
    const UltraScriptSyntax sentences = tells ? UltraScriptSyntax::Classic : otherwise == UltraScriptSyntax::Modern ? UltraScriptSyntax::Natural : otherwise;
    if (modern != english) return modern > english ? UltraScriptSyntax::Modern : sentences;
    // Nothing that tells: the one that can read it.
    if (Parse(script, otherwise).success) return otherwise;
    const UltraScriptSyntax other = otherwise == UltraScriptSyntax::Modern ? sentences : UltraScriptSyntax::Modern;
    return Parse(script, other).success ? other : otherwise;
}

} // namespace UltraCanvas

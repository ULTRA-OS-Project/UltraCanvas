// core/UltraScript/UltraScriptEnglish.cpp
// The Natural and Classic syntaxes of UltraScript - sentences, one to a line:
// see UltraScriptParser.h. What a word means - a property, a command, a
// variable - is not known here: the nodes say what was written, and the
// executor asks the objects.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScriptReading.h"

#include <cmath>
#include <set>

namespace UltraCanvas {

using namespace UltraScriptReading;

namespace {

// What stands in front of the values of a sentence: move sun by 10, 20.
bool IsPreposition(const Token& t) {
    static const std::set<std::string> words = { "to", "by", "at", "with", "from", "about", "around", "into", "onto", "using", "through", "for" };
    return t.kind == TokenKind::Word && !t.quoted && words.count(t.text) > 0;
}

// first, second ... as the number of an item; -1 for the last, -2 for none.
int OrdinalOf(const std::string& word) {
    static const char* const words[] = { "first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth" };
    for (int i = 0; i < 10; ++i) if (word == words[i]) return i;
    return word == "last" ? -1 : -2;
}

class SentenceReader : public ReaderBase {
public:
    using ReaderBase::ReaderBase;

    NodePtr Program() override {
        auto body = Make(Kind::Block, Now());
        while (!failed && Now().kind != TokenKind::End) {
            if (TakeLine()) continue;
            if (auto s = Statement(true)) Adopt(body, std::move(s));
        }
        if (failed) return nullptr;
        body->endLine = Now().line + 1;
        return body;
    }

private:
    // What stands in front of an "of": it means something else with an object
    // than alone.
    struct Part {
        enum class What { Word, Call, Item, Items, Every, Ordinal, Count, Value };
        What what = What::Value;
        Token where;
        std::vector<std::string> words;
        std::vector<NodePtr> values;
        int ordinal = 0;
        bool own = false;                    // my x: not a word of the object told
    };

    // ----- lines -----
    bool AtLineEnd() const { return Now().kind == TokenKind::Line || Now().kind == TokenKind::End; }
    bool TakeLine() { if (Now().kind != TokenKind::Line) return false; Next(); return true; }

    bool EndStatement() {
        if (failed) return false;
        if (AtLineEnd()) { TakeLine(); return true; }
        if (oneLine > 0 && IsWord("else")) return true;
        if (IsSign("=") && statementSets) Fail("Write set ... to ... to set a value: = compares", Now());
        else Fail("Expected the end of the line, not " + Shown(Now()), Now());
        return false;
    }

    // ----- statements -----
    NodePtr Statement(bool topLevel) {
        auto s = StatementOf(topLevel);
        if (s) s->endLine = LastLine();
        return s;
    }

    NodePtr Ended(NodePtr s) { return s && EndStatement() ? std::move(s) : nullptr; }

    NodePtr StatementOf(bool topLevel) {
        Level level(*this);
        if (TooDeep()) return nullptr;
        const Token start = Now();
        statementSets = false;
        if (start.kind == TokenKind::Word && !start.quoted) {
            const std::string& w = start.text;
            if (w == "tell") return TellOf();
            if (w == "if") return IfOf();
            if (w == "repeat") return RepeatOf();
            if (w == "on" || (w == "to" && After().kind == TokenKind::Word)) {
                if (!topLevel) return Fail("Write on ... at the top level of the script, not inside another block", start);
                return HandlerOf();
            }
            if (w == "set") return Ended(SetOf());
            if (w == "copy") { if (auto s = CopyOf()) return Ended(std::move(s)); if (failed) return nullptr; }
            if (w == "append") { if (auto s = AppendOf()) return Ended(std::move(s)); if (failed) return nullptr; }
            if (w == "get") { Next(); return Ended(Expression()); }
            if (w == "make" && MakesSomething()) return Ended(MakeOf());
            if (w == "exit" || w == "next" || w == "continue") {
                Next();
                if (!TakeWord("repeat") && w != "continue") return Fail("Expected repeat behind " + w + ", not " + Shown(Now()), Now());
                if (loops == 0) return Fail("\"" + w + " repeat\" belongs inside a repeat", start);
                return Ended(Make(w == "exit" ? Kind::Break : Kind::Continue, start));
            }
            if (w == "return") {
                auto n = Make(Kind::Return, start);
                Next();
                const bool bare = AtLineEnd() || (oneLine > 0 && IsWord("else"));
                Adopt(n, bare ? nullptr : Expression());
                return failed ? nullptr : Ended(std::move(n));
            }
            if (w == "global" || w == "local" || w == "property") return NamesOf(w, topLevel);
            if (w == "end") return Fail("There is nothing here for this end to close", start);
            if (w == "else") return Fail("This else has no if in front of it", start);
            if (w == "try") return Fail("try is not part of UltraScript: a script that fails changes nothing", start);
            if (w == "let" || w == "var" || w == "const") return Fail("Write set " + (After().kind == TokenKind::Word ? After().text : "x") + " to ... here", start);
            if (w == "function" && After().kind == TokenKind::Word) return Fail("Write on " + After().text + "(...) here, and end " + After().text + " below it", start);
            if (w == "for") return Fail("Write repeat with x in ... here, and end repeat below it", start);
            if (w == "while") return Fail("Write repeat while ... here, and end repeat below it", start);
            if (IsSentence()) return Ended(SentenceOf());
        }
        statementSets = true;
        return Ended(Expression());
    }

    // Statements up to an "end"; on return Now() is that end, or the else of an if.
    NodePtr Body(const Token& open, const char* what, bool elseEnds = false) {
        auto block = Make(Kind::Block, Now());
        const int outer = oneLine;
        oneLine = 0;
        while (!failed) {
            if (TakeLine()) continue;
            if (Now().kind == TokenKind::End)
                { Fail(std::string("The ") + what + " of line " + std::to_string(open.line) + " is not closed with end " + what, open); break; }
            if (IsWord("end") || (elseEnds && IsWord("else"))) break;
            if (auto s = Statement(false)) Adopt(block, std::move(s));
        }
        oneLine = outer;
        block->endLine = Now().line;
        return failed ? nullptr : std::move(block);
    }

    // end, end if, end tell ...
    bool CloseWith(const std::string& what, const Token& open) {
        Next();                                                  // end
        if (AtLineEnd()) return EndStatement();
        if (Now().kind == TokenKind::Word && Now().text == what) { Next(); return EndStatement(); }
        Fail("Expected end " + what + " for the " + what + " of line " + std::to_string(open.line) + ", not end " + Now().text, Now());
        return false;
    }

    // One statement behind then, or behind tell x to.
    NodePtr OnThisLine() {
        auto block = Make(Kind::Block, Now());
        ++oneLine;
        if (auto s = Statement(false)) Adopt(block, std::move(s));
        --oneLine;
        block->endLine = LastLine();
        return failed ? nullptr : std::move(block);
    }

    NodePtr TellOf() {
        const Token open = Now();
        auto n = Make(Kind::Tell, open);
        Next();
        Adopt(n, Expression());
        if (failed) return nullptr;
        ++told;
        NodePtr body;
        if (TakeWord("to")) body = OnThisLine();
        else if (EndStatement()) {
            body = Body(open, "tell");
            if (body && !CloseWith("tell", open)) body = nullptr;
        }
        --told;
        if (failed) return nullptr;
        Adopt(n, std::move(body));
        return failed ? nullptr : std::move(n);
    }

    NodePtr IfOf() {
        const Token open = Now();
        auto n = Make(Kind::If, open);
        Next();
        Adopt(n, Expression());
        if (failed) return nullptr;
        if (IsSign("=")) return Fail("Expected then, not \"=\"", Now());
        if (!TakeWord("then")) return Fail("Expected then behind the condition of if, not " + Shown(Now()), Now());
        NodePtr other;
        if (!AtLineEnd()) {                                      // if a then b [else c]
            Adopt(n, OnThisLine());
            if (failed) return nullptr;
            if (IsWord("else")) { Next(); other = OnThisLine(); }
            Adopt(n, std::move(other));
            return failed ? nullptr : std::move(n);
        }
        TakeLine();
        Adopt(n, Body(open, "if", true));
        if (failed) return nullptr;
        if (IsWord("else")) {
            Next();
            if (IsWord("if")) {                                  // else if: its end closes this one
                other = Statement(false);
            } else {
                if (!EndStatement()) return nullptr;
                other = Body(open, "if");
                if (failed || !CloseWith("if", open)) return nullptr;
            }
        } else if (!CloseWith("if", open)) return nullptr;
        if (failed) return nullptr;
        Adopt(n, std::move(other));
        return failed ? nullptr : std::move(n);
    }

    NodePtr RepeatOf() {
        const Token open = Now();
        Next();
        NodePtr n;
        if (AtLineEnd()) {
            n = Make(Kind::While, open);
            Adopt(n, TrueNode(open));
        } else if (IsWord("while") || IsWord("until")) {
            const bool until = IsWord("until");
            const Token word = Now();
            n = Make(Kind::While, open);
            Next();
            auto c = Expression();
            if (until && c) c = Not(word, std::move(c));
            Adopt(n, std::move(c));
        } else if (TakeWord("with")) {
            n = Counting(open);
        } else {
            n = Make(Kind::ForEach, open, "_");
            auto times = Expression();
            if (!failed && !TakeWord("times")) return Fail("Expected times behind the number of repeat, not " + Shown(Now()), Now());
            auto range = Make(Kind::Call, open, "range");
            Adopt(range, std::move(times));
            Adopt(n, std::move(range));
        }
        if (failed || !n || !EndStatement()) return nullptr;
        ++loops;
        auto body = Body(open, "repeat");
        --loops;
        if (failed || !CloseWith("repeat", open)) return nullptr;
        Adopt(n, std::move(body));
        return failed ? nullptr : std::move(n);
    }

    // repeat with i from 1 to 10 by 2; repeat with x in list. The body is still to come.
    NodePtr Counting(const Token& open) {
        std::string name;
        if (!NewName(name, "a variable")) return nullptr;
        if (TakeWord("in")) {
            auto n = Make(Kind::ForEach, open, name);
            Adopt(n, Expression());
            return failed ? nullptr : std::move(n);
        }
        if (!TakeWord("from")) return Fail("Expected in or from behind repeat with " + name + ", not " + Shown(Now()), Now());
        auto from = Plain();
        if (failed) return nullptr;
        if (!TakeWord("to")) return Fail("Expected to behind the first number of repeat, not " + Shown(Now()), Now());
        auto to = Plain();
        NodePtr by;
        if (!failed && TakeWord("by")) by = Plain();
        if (failed) return nullptr;
        auto range = Make(Kind::Call, open, "rangeTo");
        Adopt(range, std::move(from));
        Adopt(range, std::move(to));
        if (by) Adopt(range, std::move(by));
        auto n = Make(Kind::ForEach, open, name);
        Adopt(n, std::move(range));
        return failed ? nullptr : std::move(n);
    }

    NodePtr HandlerOf() {
        const Token open = Now();
        Next();
        auto f = Make(Kind::Function, open);
        const Token named = Now();
        if (IsWord("error")) return Fail("on error is not part of UltraScript: a script that fails changes nothing", open);
        if (!NewName(f->text, "a function")) return nullptr;
        if (TakeSign("(")) {
            while (!IsSign(")")) {
                const Token where = Now();
                std::string name;
                if (!NewName(name, "a parameter")) return nullptr;
                if (std::find(f->names.begin(), f->names.end(), name) != f->names.end()) return Fail("Two parameters are called " + name, where);
                f->names.push_back(name);
                if (!TakeSign(",")) break;
            }
            if (!Expect(")", "behind the parameters")) return nullptr;
        }
        if (!EndStatement()) return nullptr;
        const int outerLoops = loops;
        std::set<std::string> outerGlobals;
        outerGlobals.swap(globals);
        loops = 0;
        inHandler = true;
        auto body = Body(open, "on");
        inHandler = false;
        loops = outerLoops;
        globals.swap(outerGlobals);
        if (failed) return nullptr;
        // end, end on, end name
        Next();
        if (!AtLineEnd()) {
            const Token word = Now();
            std::string name;
            if (!TakeWord("on") && (!NewName(name, "the function") || name != f->text))
                return Fail("Expected end " + f->text + " for the function of line " + std::to_string(open.line) + ", not end " + word.text, word);
        }
        if (!EndStatement()) return nullptr;
        Adopt(f, std::move(body));
        return failed ? nullptr : std::move(f);
    }

    // global a, b; local a; property a : 3
    NodePtr NamesOf(const std::string& what, bool topLevel) {
        const Token start = Now();
        Next();
        auto several = Make(Kind::Several, start);
        do {
            const Token where = Now();
            std::string name;
            if (!NewName(name, "a variable")) return nullptr;
            if (what == "global") { if (inHandler) globals.insert(name); continue; }
            auto d = Make(Kind::Declare, where, name);
            d->names.push_back("var");
            NodePtr value;
            if (what == "property") {
                if (!topLevel) return Fail("Write property at the top level of the script", start);
                if (!TakeWord("to")) return Fail("Write property " + name + " to its value", Now());
                value = Expression();
            }
            Adopt(d, std::move(value));
            Adopt(several, std::move(d));
        } while (!failed && TakeSign(","));
        if (failed) return nullptr;
        if (several->children.size() == 1) return Ended(std::move(several->children.front()));
        return Ended(std::move(several));
    }

    // set x to 5; set fill of sun to "red"; set text of field "a" to "b" in window "c"
    NodePtr SetOf() {
        const Token word = Now();
        Next();
        const Token start = Now();
        TakeWord("the");
        if (IsWord("end") && After().kind == TokenKind::Word && After().text == "of") {      // set end of list to x
            Next(); Next();
            auto list = Reference(true);
            if (failed) return nullptr;
            if (!TakeWord("to")) return Fail("Expected to behind the list, not " + Shown(Now()), Now());
            return Appended(word, std::move(list), Plain());
        }
        auto target = Reference(true);
        if (failed) return nullptr;
        if (!TakeWord("to")) return Fail("Expected to behind what set sets, not " + Shown(Now()), Now());
        auto value = Plain();
        if (failed || !Elsewhere(target)) return nullptr;
        return Assigned(word, start, std::move(target), std::move(value));
    }

    // copy x to y: the same the other way round. Null without a "to": a command then.
    NodePtr CopyOf() {
        const size_t back = at;
        const Token word = Now();
        Next();
        if (AtLineEnd() || IsPreposition(Now())) { at = back; return nullptr; }
        auto value = Expression();
        if (failed) return nullptr;
        if (!TakeWord("to")) { at = back; return nullptr; }
        const Token start = Now();
        auto target = Reference(true);
        if (failed) return nullptr;
        return Assigned(word, start, std::move(target), std::move(value));
    }

    // append x to list. Null for append(list, x).
    NodePtr AppendOf() {
        const size_t back = at;
        const Token word = Now();
        Next();
        if (AtLineEnd() || (IsSign("(") && !Now().spaced)) { at = back; return nullptr; }
        auto value = Expression();
        if (failed) return nullptr;
        if (!TakeWord("to")) return Fail("Expected to behind what append puts into the list, not " + Shown(Now()), Now());
        return Appended(word, Reference(true), std::move(value));
    }

    NodePtr Appended(const Token& where, NodePtr list, NodePtr value) {
        auto n = Make(Kind::Call, where, "append");
        Adopt(n, std::move(list));
        Adopt(n, std::move(value));
        return failed ? nullptr : std::move(n);
    }

    NodePtr Assigned(const Token& word, const Token& start, NodePtr target, NodePtr value) {
        if (failed) return nullptr;
        if (!CanBeSet(*target) || (target->kind == Kind::Name && target->text == "it")) return Fail("Only a variable, a property or an item of a list can be set", start);
        auto n = Make(Kind::Assign, word, "=");
        n->flag = !(target->kind == Kind::Name && globals.count(target->text));
        Adopt(n, std::move(target));
        Adopt(n, std::move(value));
        return failed ? nullptr : std::move(n);
    }

    // ----- sentences -----
    // Whether the line is a verb with what it does something to - click button
    // "OK", move to 10, 20 - and not a value: fill of sun, x + 1.
    bool IsSentence() const {
        const Token& next = After();
        if (OrdinalOf(Now().text) > -2 && next.kind == TokenKind::Word && !IsReservedWord(next)) return false;      // first shape of ...
        if (IsReservedWord(Now()) || Now().text == "every" || (Now().text == "number" && next.text == "of")) return false;
        switch (next.kind) {
            case TokenKind::Line: case TokenKind::End: return told > 0;                  // delete, inside a tell
            case TokenKind::Text: case TokenKind::Number: {
                // shape "Sun" of document: that shape. log "Sun": to log it.
                const Token& behind = After(2);
                return !(behind.kind == TokenKind::Word && (behind.text == "of" || behind.text == "in")) &&
                       !(behind.kind == TokenKind::Sign && behind.text == "'s");
            }
            case TokenKind::Sign:                                        // log -5, but not a - 5
                return ((next.text == "(" || next.text == "[") && next.spaced) || next.text == "{" || (next.text == "-" && next.spaced && !After(2).spaced);
            case TokenKind::Word:
                if (next.quoted || IsPreposition(next)) return true;
                if (IsJoint(1)) return false;
                if (next.text == "else") return told > 0 && oneLine > 0;
                static const std::set<std::string> begin = { "it", "its", "my", "the", "not", "true", "false", "null", "if" };
                return !IsEnglishReserved(next.text) || begin.count(next.text) > 0;
        }
        return false;
    }

    // starts with, ends with, begins with: a comparison, not words of a name.
    bool IsJoint(size_t ahead) const {
        const Token& t = After(ahead);
        const Token& next = After(ahead + 1);
        return t.kind == TokenKind::Word && !t.quoted && (t.text == "starts" || t.text == "begins" || t.text == "ends") &&
               next.kind == TokenKind::Word && next.text == "with";
    }

    static bool IsReservedWord(const Token& t) { return t.kind == TokenKind::Word && !t.quoted && IsEnglishReserved(t.text); }

    NodePtr SentenceOf() {
        const Token verb = Now();
        Next();
        NodePtr n;
        if (AtLineEnd() || IsPreposition(Now()) || IsWord("else")) {
            n = Make(Kind::Call, verb, verb.text);
            if (told == 0) return Fail("Say what to " + verb.text + ": " + verb.text + " ... " + Now().text + " ...", verb);
        } else {
            n = Make(Kind::MemberCall, verb, verb.text);
            Adopt(n, Expression());
        }
        n->flag = true;
        if (failed || !Values(n)) return nullptr;
        if (n->kind == Kind::MemberCall && !Elsewhere(n->children[0])) return nullptr;
        return n;
    }

    // to 10, 20 / by 45 about point(1, 2): all the values behind the verb.
    bool Values(NodePtr& n) {
        for (bool first = true; !failed && IsPreposition(Now()); first = false) {
            if (first) n->names.push_back(Now().text);
            Next();
            do { Adopt(n, Plain()); } while (!failed && TakeSign(","));
        }
        return !failed;
    }

    // ... in window "Main", at the end of a sentence: of what it speaks.
    bool Elsewhere(NodePtr& target) {
        if (!IsWord("in") && !IsWord("of")) return true;
        const Token where = Now();
        Next();
        auto object = Reference(true);
        if (failed) return false;
        Node* n = target.get();
        while ((n->kind == Kind::Member || n->kind == Kind::MemberCall || n->kind == Kind::Index) && n->children[0]) n = n->children[0].get();
        if ((n->kind != Kind::Name || n->text == "it") && n->kind != Kind::Call) {
            Fail("Expected the end of the line, not " + Shown(where), where);
            return false;
        }
        n->kind = n->kind == Kind::Name ? Kind::Member : Kind::MemberCall;
        n->flag = n->kind == Kind::Member;
        n->children.insert(n->children.begin(), std::move(object));
        n->depth = 1;
        for (const auto& c : n->children) if (c) n->depth = std::max(n->depth, c->depth + 1);
        if (target->depth + n->depth > kMaxTreeDepth) { TooLong(where); return false; }
        target->depth += n->depth;                               // at least as deep as it is
        return true;
    }
    void TooLong(const Token& where) { Fail("This is too deeply nested: split it into several statements", where); }

    // make, followed by what: make circle, make a new circle.
    bool MakesSomething() const { return IsWord("make") && After().kind == TokenKind::Word && (After().quoted || !IsEnglishReserved(After().text)); }

    // make circle at 100, 100, 50 in document: document.circle(100, 100, 50).
    NodePtr MakeOf() {
        const Token word = Now();
        Next();
        TakeWord("a") || TakeWord("an");
        const bool isNew = IsWord("new") && After().kind == TokenKind::Word && !IsReservedWord(After());
        if (isNew) Next();
        const Token noun = Now();
        const auto words = Words();
        if (words.empty()) return Fail("Expected what to make, not " + Shown(noun), noun);
        auto n = Make(Kind::Make, word, JoinWords(words));
        n->flag = isNew;
        NodePtr object;
        const auto where = [&]() {
            if (object || (!IsWord("in") && !IsWord("of"))) return true;
            Next();
            object = Reference(true);
            return !failed;
        };
        Adopt(n, nullptr);
        // make text "Hello" at 10, 20
        if (Now().kind == TokenKind::Text || Now().kind == TokenKind::Number || (IsSign("(") && Now().spaced)) Adopt(n, Primary());
        if (failed || !where() || !Values(n) || !where()) return nullptr;
        n->names.clear();
        if (object) {
            n->depth = std::max(n->depth, object->depth + 1);
            n->children.front() = std::move(object);
            if (n->depth > kMaxTreeDepth) { TooLong(word); return nullptr; }
        }
        return n;
    }

    // ----- expressions -----
    // A value in which "in" is not an "of": what a sentence ends with.
    NodePtr Plain() {
        const bool outer = inIsOf;
        inIsOf = false;
        auto e = Expression();
        inIsOf = outer;
        return e;
    }

    NodePtr Expression() {
        Level level(*this);
        if (TooDeep()) return nullptr;
        return Either("or", "||");
    }

    NodePtr Either(const char* word, const char* sign) {
        const bool isOr = sign[0] == '|';
        auto left = isOr ? Either("and", "&&") : NotOf();
        while (!failed && IsWord(word)) {
            auto n = Make(Kind::Logical, Now(), sign);
            Next();
            Adopt(n, std::move(left));
            Adopt(n, isOr ? Either("and", "&&") : NotOf());
            left = std::move(n);
        }
        return failed ? nullptr : std::move(left);
    }

    static NodePtr TrueNode(const Token& where) {
        auto n = Make(Kind::Literal, where);
        n->value = UltraScriptValue(true);
        return n;
    }

    NodePtr Not(const Token& where, NodePtr e) {
        auto n = Make(Kind::Unary, where, "!");
        Adopt(n, std::move(e));
        return n;
    }

    NodePtr NotOf() {
        if (!IsWord("not")) return Comparison();
        Level level(*this);
        if (TooDeep()) return nullptr;
        const Token word = Now();
        Next();
        auto e = NotOf();
        return failed ? nullptr : Not(word, std::move(e));
    }

    NodePtr Function(const Token& where, const char* name, NodePtr a, NodePtr b = nullptr) {
        auto n = Make(Kind::Call, where, name);
        Adopt(n, std::move(a));
        if (b) Adopt(n, std::move(b));
        return n;
    }

    NodePtr Compared(const Token& where, const std::string& sign, NodePtr left) {
        auto n = Make(Kind::Binary, where, sign);
        Adopt(n, std::move(left));
        Adopt(n, AsWhat());
        return failed ? nullptr : std::move(n);
    }

    NodePtr Comparison() {
        auto left = AsWhat();
        while (!failed) {
            const Token t = Now();
            if (t.kind == TokenKind::Sign && (t.text == "=" || t.text == "==" || t.text == "!=" || t.text == "<" || t.text == ">" || t.text == "<=" || t.text == ">=")) {
                if (statementSets && t.text == "=") return left;         // x = 5 as a whole line: told apart there
                Next();
                left = Compared(t, t.text == "=" ? "==" : t.text, std::move(left));
            } else if (TakeWord("is")) {
                left = IsOf(t, std::move(left));
            } else if (TakeWord("equals")) {
                left = Compared(t, "==", std::move(left));
            } else if (IsWord("contains") || IsJoint(0) || IsWord("does")) {
                bool negate = false;
                if (TakeWord("does")) {
                    negate = true;
                    if (!TakeWord("not")) return Fail("Expected not behind does, not " + Shown(Now()), Now());
                }
                const std::string verb = Now().text;
                Next();
                const char* name = verb == "contains" || verb == "contain" ? "contains" : verb == "starts" || verb == "start" || verb == "begins" || verb == "begin" ? "startsWith"
                    : verb == "ends" || verb == "end" ? "endsWith" : verb == "equal" ? "" : nullptr;
                if (!name) return Fail("Expected contain, start with, end with or equal, not \"" + verb + "\"", t);
                if (*name == 0) { left = Compared(t, "!=", std::move(left)); continue; }
                if (std::string(name) != "contains" && !TakeWord("with")) return Fail("Expected with behind " + verb + ", not " + Shown(Now()), Now());
                left = Function(t, name, std::move(left), AsWhat());
                if (!failed && negate) left = Not(t, std::move(left));
            } else break;
        }
        return failed ? nullptr : std::move(left);
    }

    bool TakeWords(std::initializer_list<const char*> words) {
        size_t i = 0;
        for (const char* w : words) {
            const Token& t = After(i++);
            if (t.kind != TokenKind::Word || t.quoted || t.text != w) return false;
        }
        for (i = 0; i < words.size(); ++i) Next();
        return true;
    }

    // Behind "is".
    NodePtr IsOf(const Token& where, NodePtr left) {
        const bool negate = TakeWord("not");
        const char* sign = nullptr;
        if (TakeWords({ "equal", "to" })) sign = "==";
        else if (TakeWords({ "greater", "than", "or", "equal", "to" })) sign = ">=";
        else if (TakeWords({ "less", "than", "or", "equal", "to" })) sign = "<=";
        else if (TakeWords({ "greater", "than" })) sign = ">";
        else if (TakeWords({ "less", "than" })) sign = "<";
        else if (TakeWords({ "at", "least" })) sign = ">=";
        else if (TakeWords({ "at", "most" })) sign = "<=";
        if (sign) {
            const bool equal = std::string(sign) == "==";
            auto n = Compared(where, equal && negate ? "!=" : sign, std::move(left));
            return failed ? nullptr : negate && !equal ? Not(where, std::move(n)) : std::move(n);
        }
        if (TakeWord("in")) {
            auto list = AsWhat();
            if (failed) return nullptr;
            auto n = Function(where, "contains", std::move(list), std::move(left));
            return negate ? Not(where, std::move(n)) : std::move(n);
        }
        // x is visible: one name, and no value of something.
        if (Now().kind == TokenKind::Word && !Now().quoted && !IsEnglishReserved(Now().text) && !MakesSomething()) {
            const size_t back = at;
            const Token word = Now();
            const auto words = Words();
            const bool alone = AtLineEnd() || (Now().kind == TokenKind::Word && !IsWord("of") && !IsWord("in") && !IsPreposition(Now())) ||
                               (Now().kind == TokenKind::Sign && (Now().text == ")" || Now().text == "," || Now().text == "}" || Now().text == "]"));
            const std::string name = JoinWords(words);
            if (alone && name != "pi" && name != "missingValue" && !words.empty()) {
                auto n = Make(Kind::IsWhat, word, name);
                n->flag = told > 0;
                Adopt(n, std::move(left));
                return failed ? nullptr : negate ? Not(where, std::move(n)) : std::move(n);
            }
            at = back;
        }
        return Compared(where, negate ? "!=" : "==", std::move(left));
    }

    static bool IsJoinedText(const Node& n) {
        return (n.kind == Kind::Literal && n.value.IsString()) || (n.kind == Kind::Call && n.text == "toString") ||
               (n.kind == Kind::Binary && n.text == "+" && (IsJoinedText(*n.children[0]) || IsJoinedText(*n.children[1])));
    }

    // a & b: always a text. x as text: one value made of another.
    NodePtr AsWhat() {
        auto left = Sum();
        while (!failed && (IsSign("&") || IsWord("as"))) {
            const Token sign = Now();
            Next();
            if (sign.kind == TokenKind::Word) {
                const Token type = Now();
                Next();
                static const std::pair<const char*, const char*> types[] = {
                    { "text", "toString" }, { "string", "toString" }, { "integer", "toInt" }, { "number", "toReal" }, { "real", "toReal" }, { "boolean", "toBool" }, { "color", "color" } };
                const auto known = std::find_if(std::begin(types), std::end(types), [&type](const auto& t) { return type.kind == TokenKind::Word && type.text == t.first; });
                if (known == std::end(types)) return Fail("Expected text, integer, number, boolean or color behind as, not " + Shown(type), type);
                left = Function(type, known->second, std::move(left));
                continue;
            }
            auto right = Sum();
            if (failed) return nullptr;
            if (!IsJoinedText(*left) && !IsJoinedText(*right)) left = Function(sign, "toString", std::move(left));
            auto n = Make(Kind::Binary, sign, "+");
            Adopt(n, std::move(left));
            Adopt(n, std::move(right));
            left = std::move(n);
        }
        return failed ? nullptr : std::move(left);
    }

    NodePtr Sum() {
        auto left = Product();
        while (!failed && (IsSign("+") || IsSign("-"))) {
            auto n = Make(Kind::Binary, Now(), Now().text);
            Next();
            Adopt(n, std::move(left));
            Adopt(n, Product());
            left = std::move(n);
        }
        return failed ? nullptr : std::move(left);
    }

    NodePtr Product() {
        auto left = Signed();
        while (!failed && (IsSign("*") || IsSign("/") || IsSign("%") || IsWord("mod"))) {
            auto n = Make(Kind::Binary, Now(), IsWord("mod") ? "%" : Now().text);
            Next();
            Adopt(n, std::move(left));
            Adopt(n, Signed());
            left = std::move(n);
        }
        return failed ? nullptr : std::move(left);
    }

    NodePtr Signed() {
        if (!IsSign("-") && !IsSign("+")) return Reference(inIsOf);
        Level level(*this);
        if (TooDeep()) return nullptr;
        auto n = Make(Kind::Unary, Now(), Now().text);
        Next();
        Adopt(n, Signed());
        return failed ? nullptr : std::move(n);
    }

    NodePtr Shift(NodePtr number, int by) {
        if (failed || !number) return nullptr;
        if (number->kind == Kind::Literal && number->value.Type() == UltraScriptType::Integer) {
            number->value = UltraScriptValue(number->value.Integer() + by);
            number->text = number->value.ToText();
            return number;
        }
        // 1 more and 1 less is what it was.
        if (number->kind == Kind::Binary && (number->text == "+" || number->text == "-") && number->children[1]->kind == Kind::Literal &&
            number->children[1]->value.Equals(UltraScriptValue(1)) && (number->text == "+") == (by < 0))
            return std::move(number->children[0]);
        Token where;
        where.line = number->line;
        where.column = number->column;
        auto n = Make(Kind::Binary, where, by < 0 ? "-" : "+");
        auto one = Make(Kind::Literal, where, "1");
        one->value = UltraScriptValue(1);
        Adopt(n, std::move(number));
        Adopt(n, std::move(one));
        return failed ? nullptr : std::move(n);
    }

    // fill of shape "Sun" of document; sun's fill
    NodePtr Reference(bool inToo) {
        Level level(*this);
        if (TooDeep()) return nullptr;
        Part part;
        if (!ReadPart(part)) return nullptr;
        NodePtr e;
        if (part.what != Part::What::Value && !part.own && (IsWord("of") || (inToo && IsWord("in")))) {
            Next();
            auto object = Reference(inToo);
            if (failed) return nullptr;
            e = Finish(part, std::move(object));
        } else e = Finish(part, nullptr);
        while (!failed && TakeSign("'s")) {
            Part next;
            if (!ReadPart(next)) return nullptr;
            if (next.what == Part::What::Value) return Fail("Expected the name of a property or a command behind 's", next.where);
            e = Finish(next, std::move(e));
        }
        return failed ? nullptr : std::move(e);
    }

    NodePtr NameOf(const Part& p, const std::string& name) {
        auto n = Make(Kind::Name, p.where, name);
        n->flag = told > 0 && !p.own;
        if (p.words.size() > 1 && p.what == Part::What::Word) n->names = p.words;
        return n;
    }

    // `noun` of an object, or of what is told: its shapes.
    NodePtr AllOf(const Part& p, NodePtr object) {
        const std::string noun = JoinWords(p.words);
        if (noun == "item" || noun == "character") return object ? std::move(object) : Fail("Say of what: every item of ...", p.where);
        if (!object) return NameOf(p, PluralOf(noun));
        auto n = Make(Kind::Member, p.where, PluralOf(noun));
        n->flag = true;
        Adopt(n, std::move(object));
        return n;
    }

    NodePtr Finish(Part& p, NodePtr object) {
        if (failed) return nullptr;
        const std::string name = JoinWords(p.words);
        switch (p.what) {
            case Part::What::Value: return std::move(p.values.front());
            case Part::What::Word: {
                if (!object) return NameOf(p, name);
                auto n = Make(Kind::Member, p.where, name);
                n->flag = true;
                if (p.words.size() > 1) n->names = p.words;
                Adopt(n, std::move(object));
                return failed ? nullptr : std::move(n);
            }
            case Part::What::Call: {
                auto n = Make(object ? Kind::MemberCall : Kind::Call, p.where, name);
                if (object) Adopt(n, std::move(object));
                else n->flag = told > 0 && !p.own;
                for (auto& v : p.values) Adopt(n, std::move(v));
                return failed ? nullptr : std::move(n);
            }
            case Part::What::Item: {
                if (!object) return Fail("Say of what: item 1 of ...", p.where);
                auto n = Make(Kind::Index, p.where);
                Adopt(n, std::move(object));
                Adopt(n, Shift(std::move(p.values.front()), -1));
                return failed ? nullptr : std::move(n);
            }
            case Part::What::Items: {
                if (!object) return Fail("Say of what: items 1 through 3 of ...", p.where);
                auto n = Make(Kind::Call, p.where, "slice");
                Adopt(n, std::move(object));
                Adopt(n, Shift(std::move(p.values[0]), -1));
                Adopt(n, std::move(p.values[1]));
                return failed ? nullptr : std::move(n);
            }
            case Part::What::Every: return AllOf(p, std::move(object));
            case Part::What::Ordinal: {
                auto all = AllOf(p, std::move(object));
                if (failed) return nullptr;
                if (p.ordinal < 0) return Function(p.where, "last", std::move(all));
                auto n = Make(Kind::Index, p.where);
                auto number = Make(Kind::Literal, p.where, std::to_string(p.ordinal));
                number->value = UltraScriptValue(p.ordinal);
                Adopt(n, std::move(all));
                Adopt(n, std::move(number));
                return failed ? nullptr : std::move(n);
            }
            case Part::What::Count: {
                if (!object) return Fail("Say of what: number of shapes of ...", p.where);
                if (object->kind == Kind::Member && object->text == "items") object = std::move(object->children[0]);
                return Function(p.where, "count", std::move(object));
            }
        }
        return nullptr;
    }

    // The words of one name: line width. Up to a word of the language.
    std::vector<std::string> Words() {
        std::vector<std::string> words;
        if (Now().kind == TokenKind::Word && Now().quoted) { words.push_back(Now().text); Next(); return words; }
        while (Now().kind == TokenKind::Word && !Now().quoted && !IsEnglishReserved(Now().text) && (words.empty() || !IsJoint(0))) {
            words.push_back(Now().text);
            Next();
        }
        return words;
    }

    bool NewName(std::string& out, const char* what) {
        if (Now().kind != TokenKind::Word) {
            Fail(std::string("Expected the name of ") + what + ", not " + Shown(Now()), Now());
            return false;
        }
        if (IsReservedWord(Now())) {
            Fail("\"" + Now().text + "\" is a word of the language: write |" + Now().text + "| for the name of " + what, Now());
            return false;
        }
        out = JoinWords(Words());
        return true;
    }

    // Where a value begins, for "item i of".
    bool BeginsValue() const {
        const Token& t = Now();
        return t.kind == TokenKind::Number || (t.kind == TokenKind::Sign && t.text == "(" && t.spaced) ||
               (t.kind == TokenKind::Word && (t.quoted || !IsEnglishReserved(t.text)));
    }

    NodePtr ItemNumber() {
        const Token t = Now();
        if (t.kind == TokenKind::Word) {
            Part p;
            p.what = Part::What::Word;
            p.where = t;
            p.words = { t.text };
            Next();
            return NameOf(p, t.text);
        }
        return Primary();
    }

    NodePtr NumberOf(const Token& t) {
        Next();
        auto n = Make(Kind::Literal, t, t.text);
        n->value = t.value;
        return n;
    }

    // `(` or `{` was taken: the values up to the closing sign.
    bool List(NodePtr& into, const char* close, const char* what) {
        const bool outer = inIsOf;
        const bool sets = statementSets;
        inIsOf = true;
        statementSets = false;
        while (!failed && !IsSign(close)) {
            Adopt(into, Expression());
            if (failed || !TakeSign(",")) break;
        }
        inIsOf = outer;
        statementSets = sets;
        return !failed && Expect(close, what);
    }

    // a, an: said, not meant. In front of a word that goes on with the name.
    bool IsArticle() const {
        return (IsWord("a") || IsWord("an")) && After().kind == TokenKind::Word && !IsReservedWord(After()) && !IsJoint(1);
    }

    bool ReadPart(Part& p) {
        while (IsWord("the") || IsArticle()) Next();
        p.where = Now();
        const Token& t = p.where;
        if (IsWord("my")) {
            Next();
            p.own = true;
        } else if (IsWord("it") || IsWord("its")) {
            if (told == 0) { Fail("\"" + t.text + "\" is what a tell speaks to: there is none here", t); return false; }
            auto it = Make(Kind::Name, t, "it");
            it->flag = true;
            Next();
            if (t.text == "its") {
                Part of;
                if (!ReadPart(of)) return false;
                if (of.what == Part::What::Value) { Fail("Expected the name of a property or a command behind its", of.where); return false; }
                it = Finish(of, std::move(it));
            }
            return Take(p, std::move(it));
        } else if (IsWord("me")) {
            Fail("There is no me here: write my in front of a variable or a function of the script", t);
            return false;
        }
        if (Now().kind != TokenKind::Word || (IsReservedWord(Now()) && !(IsWord("contains") && IsCall(1)))) {
            if (p.own) { Fail("Expected a variable or a function of the script behind my, not " + Shown(Now()), Now()); return false; }
            return Take(p, Primary());
        }
        if (MakesSomething() && !IsCall(1)) return Take(p, MakeOf());
        const Token word = Now();
        const bool alone = After().kind != TokenKind::Word || After().quoted || IsEnglishReserved(After().text);
        if (!word.quoted && !p.own) {
            if (word.text == "true" || word.text == "false" || word.text == "null") return Take(p, Primary());
            if (word.text == "missing" && After().text == "value" && After().kind == TokenKind::Word) {
                Next(); Next();
                return Take(p, Make(Kind::Literal, t));
            }
            if ((word.text == "every" || OrdinalOf(word.text) > -2) && !alone) {
                p.what = word.text == "every" ? Part::What::Every : Part::What::Ordinal;
                p.ordinal = OrdinalOf(word.text);
                Next();
                p.words = Words();
                return true;
            }
            if (word.text == "number" && After().kind == TokenKind::Word && After().text == "of") {
                p.what = Part::What::Count;
                Next();
                return true;
            }
            if (word.text == "item" || word.text == "character" || word.text == "items" || word.text == "characters") {
                Next();
                if (BeginsValue()) {
                    const bool several = word.text.back() == 's';
                    p.what = several ? Part::What::Items : Part::What::Item;
                    p.values.push_back(ItemNumber());
                    if (!several) return !failed;
                    if (!TakeWord("through") && !TakeWord("thru") && !TakeWord("to")) { Fail("Expected through behind the first number of the items, not " + Shown(Now()), Now()); return false; }
                    p.values.push_back(ItemNumber());
                    return !failed;
                }
                --at;
            }
        }
        // contains(list, x): a function called like a word of the language.
        if (IsWord("contains")) { p.words = { word.text }; Next(); }
        else p.words = Words();
        p.what = Part::What::Word;
        if (IsSign("(") && !Now().spaced) {
            Next();
            p.what = Part::What::Call;
            auto values = Make(Kind::ListOf, t);
            if (!List(values, ")", "behind the values")) return false;
            for (auto& v : values->children) p.values.push_back(std::move(v));
        } else if (Now().kind == TokenKind::Text || Now().kind == TokenKind::Number || IsSign("{")) {        // shape "Sun", page 2
            p.what = Part::What::Call;
            p.values.push_back(Primary());
        }
        return !failed;
    }

    bool IsCall(size_t ahead) const { const Token& t = After(ahead); return t.kind == TokenKind::Sign && t.text == "(" && !t.spaced; }

    bool Take(Part& p, NodePtr value) {
        p.what = Part::What::Value;
        p.values.clear();
        p.values.push_back(std::move(value));
        return !failed;
    }

    NodePtr Primary() {
        const Token t = Now();
        switch (t.kind) {
            case TokenKind::Number: {
                auto n = NumberOf(t);
                // 10 mm: mm(10). The unit is a function of the application.
                if (Now().kind != TokenKind::Word || Now().quoted || IsEnglishReserved(Now().text) || IsJoint(0) || IsWord("div")) return n;
                auto unit = Make(Kind::Call, Now(), Now().text);
                Next();
                Adopt(unit, std::move(n));
                return unit;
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
                if (t.text == "not") return NotOf();
                if (TakeWord("if")) {                                // if a then b else c, as a value
                    auto n = Make(Kind::Choice, t);
                    Adopt(n, Expression());
                    if (failed) return nullptr;
                    if (!TakeWord("then")) return Fail("Expected then behind the condition of if, not " + Shown(Now()), Now());
                    Adopt(n, Expression());
                    if (failed) return nullptr;
                    if (!TakeWord("else")) return Fail("Expected else: an if that is a value needs both", Now());
                    Adopt(n, Expression());
                    return failed ? nullptr : std::move(n);
                }
                return Fail("Expected a value, not the word \"" + t.text + "\"", t);
            }
            case TokenKind::Sign:
                if (TakeSign("(")) {
                    auto inner = Make(Kind::ListOf, t);
                    if (!List(inner, ")", "to close the bracket")) return nullptr;
                    if (inner->children.size() != 1) return Fail("Between ( and ) stands one value; a list is written {1, 2}", t);
                    return std::move(inner->children.front());
                }
                if (IsSign("{") || IsSign("[")) {
                    const char* close = IsSign("{") ? "}" : "]";
                    Next();
                    auto n = Make(Kind::ListOf, t);
                    return List(n, close, "behind the items of the list") ? std::move(n) : nullptr;
                }
                break;
            default: break;
        }
        return Fail("Expected a value, not " + Shown(t), t);
    }

    std::set<std::string> globals;           // of the function being read
    int told = 0;                            // how many tells are open
    int oneLine = 0;                         // inside: if a then ..., tell x to ...
    bool inHandler = false;
    bool inIsOf = true;
    bool statementSets = false;              // a line that began like a value: "x = 5" is meant as set
};

} // namespace

std::unique_ptr<ReaderBase> UltraScriptReading::EnglishReader(std::vector<Token> tokens) {
    return std::make_unique<SentenceReader>(std::move(tokens));
}

} // namespace UltraCanvas

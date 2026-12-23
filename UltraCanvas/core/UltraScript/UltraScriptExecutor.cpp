// core/UltraScript/UltraScriptExecutor.cpp
// Runs an UltraScript program: see UltraScriptExecutor.h.
// Version: 1.1.0 - Natural and Classic: tell, and sentences whose words the objects explain
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptExecutor.h"
#include "UltraScriptReading.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace UltraCanvas {

namespace {

using Node = UltraScriptNode;
using Kind = UltraScriptNodeKind;
using Type = UltraScriptType;
using Value = UltraScriptValue;

// What the script's own calls may take of the program's stack. Only a desktop's
// main thread has 8 MB of it (Linux, macOS); Windows, Android's application
// thread and iOS give 1 MB, and a page's engine keeps about as much for itself.
#if (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && !TARGET_OS_IPHONE)
constexpr size_t kStackForScript = 2u * 1024u * 1024u;
#else
constexpr size_t kStackForScript = 500u * 1024u;
#endif

uintptr_t StackPosition() {
#if defined(__GNUC__) || defined(__clang__)
    return reinterpret_cast<uintptr_t>(__builtin_frame_address(0));
#else
    volatile char here = 0;
    return reinterpret_cast<uintptr_t>(&here);
#endif
}

struct Variable {
    std::string name;
    Value value;
    bool constant = false;
};
using Scope = std::vector<Variable>;
using Frame = std::vector<Scope>;            // the innermost scope last

enum class Flow { Next, Break, Continue, Return };

// Something a script can set: a variable, a property, an item of a list.
struct Place {
    Kind kind = Kind::Name;
    Value object;                            // of a property, the list of an item
    int64_t index = 0;
};

class ScriptRun {
public:
    ScriptRun(const UltraScriptEnvironment& environment, const UltraScriptExecutor& settings)
        : names(environment), executor(settings), stackStart(StackPosition()), started(std::chrono::steady_clock::now()) {}

    UltraScriptResult Run(const Node& body) {
        frames.emplace_back(1);
        for (const auto& s : body.children) {
            if (!s || s->kind != Kind::Function) continue;
            if (!functions.emplace(s->text, s.get()).second) Fail(*s, "There are two functions called " + s->text, "SyntaxError");
        }
        // The script's answer: its last statement, when that is a value. When
        // that is a tell, the last one in there.
        const Node* answer = body.children.empty() ? nullptr : body.children.back().get();
        while (answer && answer->kind == Kind::Tell)
            answer = answer->children[1]->kind != Kind::Block ? answer->children[1].get() : answer->children[1]->children.empty() ? nullptr : answer->children[1]->children.back().get();
        if (answer && IsQuestion(answer->kind)) asked = answer;
        for (size_t i = 0; i < body.children.size() && !failed; ++i)
            if (Do(*body.children[i]) == Flow::Return) { reply = returned; break; }
        UltraScriptResult r = std::move(result);
        r.success = !failed;
        if (!failed) {
            r.value = reply;
            if (!reply.IsNull()) r.valueText = reply.ToText();
        }
        r.executionTime = Seconds();
        return r;
    }

private:
    // An expression that is there for its value.
    static bool IsQuestion(Kind k) {
        switch (k) {
            case Kind::Literal: case Kind::Name: case Kind::ListOf: case Kind::Unary: case Kind::Binary: case Kind::Logical:
            case Kind::Choice: case Kind::Member: case Kind::Index: case Kind::Call: case Kind::MemberCall: case Kind::IsWhat: case Kind::Make: return true;
            default: return false;
        }
    }

    double Seconds() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count(); }

    // ----- failure and limits -----
    Value Fail(const Node& where, const std::string& message, const char* type = "RuntimeError") {
        if (!failed) {
            failed = true;
            result.errorMessage = message;
            result.errorType = type;
            result.errorLine = where.line;
            result.errorColumn = where.column;
        }
        return Value();
    }

    // Before every step: time, the application's wish to stop, and the stack.
    bool MayGoOn(const Node& where) {
        if (failed) return false;
        if ((++steps & 0x3FF) == 0 && !InTime(where)) return false;
        const uintptr_t now = StackPosition();
        const size_t used = now < stackStart ? stackStart - now : now - stackStart;
        if (used > kStackForScript) { Fail(where, "This is nested too deeply: does a function call itself without an end?"); return false; }
        return true;
    }

    bool InTime(const Node& where) {
        if (executor.limits.seconds > 0 && Seconds() > executor.limits.seconds) {
            Fail(where, "The script was stopped: it ran for more than " + UltraScriptNumberText(executor.limits.seconds) + " seconds", "Stopped");
            return false;
        }
        if (executor.onKeepRunning && !executor.onKeepRunning()) {
            Fail(where, "The script was stopped", "Stopped");
            return false;
        }
        return true;
    }

    // ----- variables -----
    Variable* Find(const std::string& name) {
        Frame& frame = frames.back();
        for (auto scope = frame.rbegin(); scope != frame.rend(); ++scope)
            for (auto& v : *scope) if (v.name == name) return &v;
        if (frames.size() > 1)
            for (auto& v : frames.front().front()) if (v.name == name) return &v;
        return nullptr;
    }

    bool Declare(const Node& n, Value value) {
        const bool wide = !n.names.empty() && n.names.front() == "var";       // var belongs to the whole function
        Scope& scope = wide ? frames.back().front() : frames.back().back();
        for (auto& v : scope) {
            if (v.name != n.text) continue;
            if (v.constant || n.flag) { Fail(n, "There is already a " + std::string(v.constant ? "const" : "variable") + " called " + n.text); return false; }
            v.value = std::move(value);
            return true;
        }
        scope.push_back({ n.text, std::move(value), n.flag });
        return true;
    }

    std::vector<std::string> KnownNames(bool callable) const {
        std::vector<std::string> known;
        if (callable) {
            for (const auto& f : functions) known.push_back(f.first);
            for (const auto& f : names.Functions()) known.push_back(f.name);
        } else {
            for (const auto& scope : frames.back()) for (const auto& v : scope) known.push_back(v.name);
            for (const auto& v : frames.front().front()) known.push_back(v.name);
            for (const auto& g : names.Globals()) known.push_back(g.name);
        }
        return known;
    }

    static std::string DidYouMean(const std::string& wrong, const std::vector<std::string>& known) {
        const std::string nearest = UltraScriptNearestName(wrong, known);
        return nearest.empty() ? std::string() : ". Did you mean " + nearest + "?";
    }

    Value Read(const Node& n) {
        if (n.flag) {
            if (n.text == "it") return told.back();
            if (const Value* object = ToldWith(n.text, true)) return ReadMember(n, *object);
            if (const Value* object = ToldWith(n.text, false)) return Command(n, *object, *CommandOf(*object, n.text), {});
        }
        if (const Variable* v = Find(n.text)) return v->value;
        if (const auto* g = names.FindGlobal(n.text)) return g->value;
        if (functions.count(n.text) || names.FindFunction(n.text)) return Fail(n, n.text + " is a function: write " + n.text + "(...) to call it");
        Value last;
        if (LastWord(n, last)) return Speak(n, UltraScriptReading::JoinWords(n.names, 0, n.names.size() - 1), "", &last, {});
        if (failed) return Value();
        return Fail(n, "There is no variable called " + n.text + DidYouMean(n.text, KnownNames(false)));
    }

    // ----- Natural and Classic -----
    // Inside a tell the words of the object told come first; of several tells
    // around each other, those of the innermost.
    const Value* ToldWith(const std::string& name, bool property) const {
        for (size_t i = told.size(); i > toldFrom; --i) {
            const UltraScriptClass& c = told[i - 1].ObjectValue()->GetScriptClass();
            if (property ? c.FindProperty(name) != nullptr : c.FindCommand(name) != nullptr) return &told[i - 1];
        }
        return nullptr;
    }

    static const UltraScriptCommand* CommandOf(const Value& v, const std::string& name) {
        return v.IsObject() && !name.empty() ? v.ObjectValue()->GetScriptClass().FindCommand(name) : nullptr;
    }

    // Of "duplicate sun", read as one name: the variable sun.
    bool LastWord(const Node& n, Value& out) {
        if (n.names.size() < 2) return false;
        const std::string& word = n.names.back();
        if (const Value* object = n.kind == Kind::Name && n.flag ? ToldWith(word, true) : nullptr) {
            Node last;
            last.line = n.line;
            last.column = n.column;
            last.text = word;
            out = ReadMember(last, *object);
            return !failed;
        }
        if (const Variable* v = Find(word)) out = v->value;
        else if (const auto* g = names.FindGlobal(word)) out = g->value;
        else return false;
        return true;
    }

    static bool HoldsObjects(const Value& v) {
        if (!v.IsList() || v.ListValue()->items.empty()) return false;
        const auto& items = v.ListValue()->items;
        return std::all_of(items.begin(), items.end(), [](const Value& i) { return i.IsObject(); });
    }

    // One command to each object of a list. What they answer, unless that is
    // nothing.
    Value Each(const Value& list, const std::function<Value(const Value&)>& act) {
        const std::vector<Value> items = list.ListValue()->items;           // as they are now
        std::vector<Value> answers;
        for (const auto& item : items) {
            answers.push_back(act(item));
            if (failed) return Value();
        }
        const bool silent = std::all_of(answers.begin(), answers.end(), [](const Value& v) { return v.IsNull(); });
        return silent ? Value() : Value::List(std::move(answers));
    }

    // A sentence: `verb` what (`object`) to what (`arguments`). The object's
    // own command, that of what a tell speaks to, or a function.
    Value Speak(const Node& n, const std::string& verb, const std::string& joint, const Value* object, std::vector<Value> arguments) {
        // "move sun to 5, 5": moveTo, when there is one.
        // "move sun to layer ...": moveToLayer.
        const std::string kind = joint.empty() || arguments.size() != 1 || !arguments.front().IsObject() ? std::string() : arguments.front().TypeName();
        const std::string verbs[] = { kind.empty() ? std::string() : UltraScriptReading::JoinWords({ verb, joint, kind }),
                                      joint.empty() ? std::string() : UltraScriptReading::JoinWords({ verb, joint }), verb };
        if (object) {
            for (const auto& v : verbs) if (const auto* c = CommandOf(*object, v)) return Command(n, *object, *c, std::move(arguments));
            if (HoldsObjects(*object)) {
                for (const auto& v : verbs) {
                    if (!CommandOf(object->ListValue()->items.front(), v)) continue;
                    return Each(*object, [&](const Value& item) {
                        const auto* c = CommandOf(item, v);
                        return c ? Command(n, item, *c, arguments) : NoMember(n, item, item.ObjectValue()->GetScriptClass().MemberNames(), v);
                    });
                }
            }
        }
        const std::vector<Value> own = arguments;                            // without the object
        if (object) arguments.insert(arguments.begin(), *object);
        for (const auto& v : verbs) if (const Value* o = v.empty() ? nullptr : ToldWith(v, false)) return Command(n, *o, *CommandOf(*o, v), std::move(arguments));
        const auto f = functions.find(verb);
        if (f != functions.end()) return CallOwn(n, *f->second, std::move(arguments));
        if (const auto* library = names.FindFunction(verb)) {
            if (object && library->receiver > 0) {                            // its place is not the first
                arguments = own;
                arguments.insert(arguments.begin() + std::min<std::ptrdiff_t>(library->receiver, static_cast<std::ptrdiff_t>(arguments.size())), *object);
            }
            return CallBuiltIn(n, *library, std::move(arguments));
        }
        if (object && object->IsList() && object->ListValue()->items.empty()) return Value();       // nothing there to do it to
        if (object && object->IsNull()) return Fail(n, "There is nothing here to " + verb + ": it is null", "TypeError");
        if (object && object->IsObject()) return NoMember(n, *object, object->ObjectValue()->GetScriptClass().MemberNames(), verb);
        std::vector<std::string> known = KnownNames(true);
        for (size_t i = told.size(); i > toldFrom; --i)
            for (const auto& c : told[i - 1].ObjectValue()->GetScriptClass().Commands()) known.push_back(c.name);
        return Fail(n, "There is no command or function called " + verb + DidYouMean(verb, known));
    }

    // MemberCall with a flag. "clear selection of document" is clearSelection
    // of the document, when it has that.
    Value Sentence(const Node& n) {
        const Node& what = *n.children[0];
        const std::string joint = n.names.empty() ? std::string() : n.names.front();
        std::vector<Value> arguments;
        Value object;
        const std::string joined = what.flag && (what.kind == Kind::Member || what.kind == Kind::Name) && what.text != "it"
            ? UltraScriptReading::JoinWords({ n.text, what.text }) : std::string();
        if (what.kind == Kind::Member && what.flag) {
            const Value owner = Evaluate(*what.children[0]);
            if (failed) return Value();
            if (const auto* c = CommandOf(owner, joined)) return Arguments(n, 1, arguments) ? Command(n, owner, *c, std::move(arguments)) : Value();
            if (n.children.size() == 1 && owner.IsObject() && owner.ObjectValue()->GetScriptClass().FindProperty(joined)) {
                Node whole;
                whole.line = n.line;
                whole.column = n.column;
                whole.text = joined;
                return ReadMember(whole, owner);
            }
            object = ReadMember(what, owner);
        } else {
            if (!joined.empty())
                if (const Value* owner = ToldWith(joined, false)) return Arguments(n, 1, arguments) ? Command(n, *owner, *CommandOf(*owner, joined), std::move(arguments)) : Value();
            object = Evaluate(what);
        }
        if (failed) return Value();
        for (const auto& ending : UltraScriptReading::EndingCommands(n)) {               // bring sun to front
            if (const auto* c = CommandOf(object, ending); c && c->parameters.empty()) return Command(n, object, *c, {});
            if (!HoldsObjects(object) || !CommandOf(object.ListValue()->items.front(), ending)) continue;
            return Each(object, [&](const Value& item) {
                const auto* c = CommandOf(item, ending);
                return c ? Command(n, item, *c, {}) : NoMember(n, item, item.ObjectValue()->GetScriptClass().MemberNames(), ending);
            });
        }
        if (!Arguments(n, 1, arguments)) return Value();
        return Speak(n, n.text, joint, &object, std::move(arguments));
    }

    // make new layer "Back" in document: newLayer("Back") of it, else layer.
    Value MakeWhat(const Node& n) {
        const std::string words[] = { n.flag ? UltraScriptReading::JoinWords({ "new", n.text }) : std::string(), n.text };
        std::vector<Value> arguments;
        if (n.children[0]) {
            const Value object = Evaluate(*n.children[0]);
            if (failed || !Arguments(n, 1, arguments)) return Value();
            for (const auto& w : words) if (const auto* c = CommandOf(object, w)) return Command(n, object, *c, std::move(arguments));
            if (object.IsObject()) return NoMember(n, object, object.ObjectValue()->GetScriptClass().MemberNames(), n.text);
            return Fail(n, "Only an object can make something, not " + Described(object), "TypeError");
        }
        if (!Arguments(n, 1, arguments)) return Value();
        for (const auto& w : words) {
            if (w.empty()) continue;
            if (const Value* o = ToldWith(w, false)) return Command(n, *o, *CommandOf(*o, w), std::move(arguments));
            const auto f = functions.find(w);
            if (f != functions.end()) return CallOwn(n, *f->second, std::move(arguments));
            if (const auto* library = names.FindFunction(w)) return CallBuiltIn(n, *library, std::move(arguments));
        }
        return Speak(n, n.text, "", nullptr, std::move(arguments));
    }

    Flow Tell(const Node& n) {
        const Value to = Evaluate(*n.children[0]);
        if (failed) return Flow::Next;
        const auto speak = [&](const Value& object) {
            told.push_back(object);
            const Flow flow = Do(*n.children[1]);
            told.pop_back();
            return flow;
        };
        if (to.IsObject()) return speak(to);
        if (to.IsList() && (to.ListValue()->items.empty() || HoldsObjects(to))) {        // to every one of them
            const std::vector<Value> items = to.ListValue()->items;
            asked = nullptr;                                 // no one answer
            for (const auto& item : items) {
                const Flow flow = speak(item);
                if (failed || flow == Flow::Break || flow == Flow::Return) return flow;
            }
            return Flow::Next;
        }
        Fail(*n.children[0], to.IsNull() ? "There is nothing here to tell: it is null" : "Only an object can be told something, not " + Described(to), "TypeError");
        return Flow::Next;
    }

    // x is visible: that property of it. Without one: whether it is what is
    // called so.
    Value IsWhat(const Node& n) {
        const Value v = Evaluate(*n.children[0]);
        if (failed) return Value();
        if (v.IsObject() && v.ObjectValue()->GetScriptClass().FindProperty(n.text)) return Value(ReadMember(n, v).IsTrue());
        const bool isName = Find(n.text) || names.FindGlobal(n.text) || (n.flag && ToldWith(n.text, true));
        if (!isName && v.IsObject()) return NoMember(n, v, v.ObjectValue()->GetScriptClass().MemberNames(), n.text);
        const Value other = Read(n);
        return failed ? Value() : Value(v.Equals(other));
    }

    // ----- statements -----
    Flow Block(const Node& n) {
        frames.back().emplace_back();
        Flow flow = Flow::Next;
        for (const auto& s : n.children) {
            if (s) flow = Do(*s);
            if (failed || flow != Flow::Next) break;
        }
        frames.back().pop_back();
        return flow;
    }

    Flow Do(const Node& n) {
        if (!MayGoOn(n)) return Flow::Next;
        switch (n.kind) {
            case Kind::Block: return Block(n);
            case Kind::Several:
                for (const auto& d : n.children) { Do(*d); if (failed) break; }
                return Flow::Next;
            case Kind::Declare: {
                Value v = n.children[0] ? Evaluate(*n.children[0]) : Value();
                if (!failed) Declare(n, std::move(v));
                return Flow::Next;
            }
            case Kind::If: {
                const bool yes = Evaluate(*n.children[0]).IsTrue();
                if (failed) return Flow::Next;
                if (yes) return Do(*n.children[1]);
                return n.children[2] ? Do(*n.children[2]) : Flow::Next;
            }
            case Kind::While: return While(n);
            case Kind::For: return For(n);
            case Kind::ForEach: return ForEach(n);
            case Kind::Break: return Flow::Break;
            case Kind::Continue: return Flow::Continue;
            case Kind::Return:
                returned = n.children[0] ? Evaluate(*n.children[0]) : Value();
                return Flow::Return;
            case Kind::Function: return Flow::Next;          // known from the start
            case Kind::Tell: return Tell(n);
            default: {
                Value v = Evaluate(n);
                if (&n == asked) reply = std::move(v);
                return Flow::Next;
            }
        }
    }

    Flow While(const Node& n) {
        while (Evaluate(*n.children[0]).IsTrue() && !failed) {
            const Flow flow = Do(*n.children[1]);
            if (failed || flow == Flow::Break) break;
            if (flow == Flow::Return) return flow;
        }
        return Flow::Next;
    }

    Flow For(const Node& n) {
        frames.back().emplace_back();                        // the loop's own variable
        Flow out = Flow::Next;
        if (n.children[0]) Do(*n.children[0]);
        while (!failed && (!n.children[1] || Evaluate(*n.children[1]).IsTrue()) && !failed) {
            const Flow flow = Do(*n.children[3]);
            if (failed || flow == Flow::Break) break;
            if (flow == Flow::Return) { out = flow; break; }
            if (n.children[2]) Evaluate(*n.children[2]);
            else if (!MayGoOn(n)) break;
        }
        frames.back().pop_back();
        return out;
    }

    Flow ForEach(const Node& n) {
        const Value from = Evaluate(*n.children[0]);
        if (failed) return Flow::Next;
        std::vector<Value> items;                            // as they are now: the loop may change the list
        if (from.IsList()) items = from.ListValue()->items;
        else if (from.IsString()) {
            const std::string& text = from.Text();
            for (size_t at = 0; at < text.size();) {
                size_t end = at + 1;
                while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) ++end;
                items.emplace_back(text.substr(at, end - at));
                at = end;
            }
        } else {
            Fail(*n.children[0], from.IsNumber() ? "for goes through a list, not a number: write range(" + from.ToText() + ")"
                                                 : "for goes through a list, not " + from.TypeName(), "TypeError");
            return Flow::Next;
        }
        for (auto& item : items) {
            frames.back().emplace_back();
            frames.back().back().push_back({ n.text, std::move(item), false });
            const Flow flow = Do(*n.children[1]);
            frames.back().pop_back();
            if (failed || flow == Flow::Break) break;
            if (flow == Flow::Return) return flow;
        }
        return Flow::Next;
    }

    // ----- expressions -----
    Value Evaluate(const Node& n) {
        if (!MayGoOn(n)) return Value();
        switch (n.kind) {
            case Kind::Literal: return n.value;
            case Kind::Name: return Read(n);
            case Kind::ListOf: return MakeList(n);
            case Kind::Unary: return Unary(n);
            case Kind::Binary: return Binary(n);
            case Kind::Logical: {
                Value left = Evaluate(*n.children[0]);
                if (failed || left.IsTrue() == (n.text == "||")) return left;
                return Evaluate(*n.children[1]);
            }
            case Kind::Choice: {
                const bool yes = Evaluate(*n.children[0]).IsTrue();
                return failed ? Value() : Evaluate(*n.children[yes ? 1 : 2]);
            }
            case Kind::Member: {
                const Value object = Evaluate(*n.children[0]);
                return failed ? Value() : ReadMember(n, object);
            }
            case Kind::Index: return ReadIndex(n);
            case Kind::Call: return CallFunction(n);
            case Kind::MemberCall: return n.flag ? Sentence(n) : CallMember(n);
            case Kind::IsWhat: return IsWhat(n);
            case Kind::Make: return MakeWhat(n);
            case Kind::Assign: return Assign(n);
            case Kind::Step: return StepBy(n);
            default: return Fail(n, "This has no value");
        }
    }

    Value MakeList(const Node& n) {
        std::vector<Value> items;
        items.reserve(n.children.size());
        for (const auto& c : n.children) {
            items.push_back(Evaluate(*c));
            if (failed) return Value();
        }
        return Value::List(std::move(items));
    }

    Value Unary(const Node& n) {
        const Value v = Evaluate(*n.children[0]);
        if (failed) return Value();
        if (n.text == "!") return Value(!v.IsTrue());
        Value number;
        if (!UltraScriptConvert(v, Type::Number, number)) return Fail(n, "Only a number can have a sign, not " + v.TypeName(), "TypeError");
        if (n.text == "+") return number;
        if (number.Type() == Type::Integer && number.Integer() > INT64_MIN) return Value(-number.Integer());
        return Value(-number.Number());
    }

    Value Binary(const Node& n) {
        const Value a = Evaluate(*n.children[0]);
        if (failed) return Value();
        const Value b = Evaluate(*n.children[1]);
        if (failed) return Value();
        return Combine(n, n.text, a, b);
    }

    // a op b. `op` without the = of a compound assignment.
    Value Combine(const Node& n, const std::string& op, const Value& a, const Value& b) {
        if (op == "==") return Value(a.Equals(b));
        if (op == "!=") return Value(!a.Equals(b));
        if (op == "+" && (a.IsString() || b.IsString())) {
            std::string text = a.ToText();
            text += b.ToText();
            if (text.size() > executor.limits.textBytes) return Fail(n, "The text grows too long");
            return Value(std::move(text));
        }
        const bool compares = op[0] == '<' || op[0] == '>';
        if (compares && a.IsString() && b.IsString()) return Value(Compare(op, a.Text().compare(b.Text())));
        Value x, y;
        if (!UltraScriptConvert(a, Type::Number, x) || !UltraScriptConvert(b, Type::Number, y)) {
            const Value& wrong = UltraScriptConvert(a, Type::Number, x) ? b : a;
            std::string message = std::string(compares ? "Only numbers, or two texts, can be compared with " : "Only numbers can be used with ") + op + ", not " + Described(wrong);
            if (op == "+" && a.IsList()) message += ". Put a value into a list with append(list, value)";
            return Fail(n, message, "TypeError");
        }
        if (compares) {
            const double p = x.Number(), q = y.Number();
            if (std::isnan(p) || std::isnan(q)) return Value(false);
            return Value(Compare(op, p < q ? -1 : p > q ? 1 : 0));
        }
        return Calculate(n, op[0], x, y);
    }

    static bool Compare(const std::string& op, int order) {
        if (op == "<") return order < 0;
        if (op == "<=") return order <= 0;
        if (op == ">") return order > 0;
        return order >= 0;
    }

    Value Calculate(const Node& n, char op, const Value& x, const Value& y) {
        const double p = x.Number(), q = y.Number();
        if ((op == '/' || op == '%') && q == 0) return Fail(n, "Nothing can be divided by 0");
        double v = 0;
        switch (op) {
            case '+': v = p + q; break;
            case '-': v = p - q; break;
            case '*': v = p * q; break;
            case '/': v = p / q; break;
            default: v = std::fmod(p, q); break;
        }
        // Two integers stay exact while the result fits; past that, a real.
        if (x.Type() == Type::Integer && y.Type() == Type::Integer && std::fabs(v) < 9.0e18) {
            const int64_t i = x.Integer(), j = y.Integer();
            switch (op) {
                case '+': return Value(i + j);
                case '-': return Value(i - j);
                case '*': return Value(i * j);
                case '%': return Value(j == -1 ? int64_t{0} : i % j);
                default: if (j != -1 && i % j == 0) return Value(i / j);
            }
        }
        if (!std::isfinite(v)) return Fail(n, "This number is too large");
        return Value(v);
    }

    // "string "abc"", "Shape "Sun"", "null".
    static std::string Described(const Value& v) {
        if (v.IsNull() || v.IsObject()) return v.ToText();
        std::string text = v.ToText();
        if (UltraScriptTextLength(text) > 40) text = UltraScriptTextPart(text, 0, 40) + "...";
        return v.IsList() ? "the list " + text : v.IsString() ? "the text \"" + text + "\"" : v.TypeName() + " " + text;
    }

    // ----- behind the dot -----
    Value NoMember(const Node& n, const Value& object, const std::vector<std::string>& known, const std::string& name) {
        return Fail(n, Named(object) + " has no " + name + DidYouMean(name, known));
    }

    static std::string Named(const Value& v) {
        const std::string type = v.TypeName();
        const bool vowel = !type.empty() && std::string("aeiouAEIOU").find(type[0]) != std::string::npos;
        return (vowel ? "An " : "A ") + type;
    }

    Value ReadMember(const Node& n, const Value& object) {
        if (object.IsNull()) return Fail(n, "There is nothing here to ask for ." + n.text + ": it is null", "TypeError");
        if (object.IsObject()) {
            const auto o = object.ObjectValue();
            const UltraScriptClass& c = o->GetScriptClass();
            const UltraScriptProperty* p = c.FindProperty(n.text);
            if (!p) {
                if (n.flag && n.kind == Kind::Member) {
                    if (const auto* command = c.FindCommand(n.text)) return Command(n, object, *command, {});       // duplicate of sun
                    Value last;                                               // "shape n" of document
                    if (LastWord(n, last))
                        if (const auto* command = c.FindCommand(UltraScriptReading::JoinWords(n.names, 0, n.names.size() - 1))) return Command(n, object, *command, { last });
                }
                if (const auto* command = c.FindCommand(n.text))
                    return Fail(n, n.text + " is a command: write " + UltraScriptSignature(command->name, command->parameters));
                return NoMember(n, object, c.MemberNames(), n.text);
            }
            UltraScriptCall call;
            call.log = Log();
            Value v = p->get(*o, call);
            return call.Failed() ? Fail(n, call.Message()) : v;
        }
        // name of every shape of document
        if (n.flag && n.kind == Kind::Member && HoldsObjects(object) && n.text != "length" && n.text != "count")
            return Each(object, [&](const Value& item) { return ReadMember(n, item); });
        std::vector<std::string> known;
        const auto part = [&](const char* name, const Value& v, Value& out) {
            known.push_back(name);
            if (n.text != name) return false;
            out = v;
            return true;
        };
        Value v;
        switch (object.Type()) {
            case Type::String:
                if (part("length", Value(static_cast<int64_t>(UltraScriptTextLength(object.Text()))), v)) return v;
                break;
            case Type::List: {
                const Value size(static_cast<int64_t>(object.ListValue()->items.size()));
                if (part("length", size, v) || part("count", size, v)) return v;
                break;
            }
            case Type::Point: {
                const Point2Dd p = object.PointValue();
                if (part("x", p.x, v) || part("y", p.y, v)) return v;
                break;
            }
            case Type::Rect: {
                const Rect2Dd r = object.RectValue();
                if (part("x", r.x, v) || part("y", r.y, v) || part("width", r.width, v) || part("height", r.height, v) ||
                    part("left", r.x, v) || part("top", r.y, v) || part("right", r.x + r.width, v) || part("bottom", r.y + r.height, v) ||
                    part("centerX", r.x + r.width / 2, v) || part("centerY", r.y + r.height / 2, v)) return v;
                break;
            }
            case Type::Color: {
                const Color c = object.ColorValue();
                if (part("red", static_cast<int>(c.r), v) || part("green", static_cast<int>(c.g), v) ||
                    part("blue", static_cast<int>(c.b), v) || part("alpha", static_cast<int>(c.a), v)) return v;
                break;
            }
            default: break;
        }
        if (const auto* f = names.FindFunction(n.text); f && f->receiver >= 0) return Fail(n, n.text + " is a function: write ." + n.text + "(...)");
        return NoMember(n, object, known, n.text);
    }

    Value ReadIndex(const Node& n) {
        const Value list = Evaluate(*n.children[0]);
        if (failed) return Value();
        const Value index = Evaluate(*n.children[1]);
        if (failed) return Value();
        return ReadItem(n, list, index);
    }

    // The number of an item: a whole one.
    bool ItemNumber(const Node& n, const Value& index, int64_t& out) {
        Value v;
        if (!UltraScriptConvert(index, Type::Number, v) || v.Number() != std::floor(v.Number()) || std::fabs(v.Number()) > 9.0e15) {
            Fail(n, "An item is asked for by its number, not by " + Described(index), "TypeError");
            return false;
        }
        out = v.Integer();
        return true;
    }

    Value ReadItem(const Node& n, const Value& list, const Value& index) {
        if (!list.IsList() && !list.IsString()) return Fail(n, "Only a list or a text has items, not " + Described(list), "TypeError");
        int64_t i = 0;
        if (!ItemNumber(n, index, i)) return Value();
        const auto size = static_cast<int64_t>(list.IsList() ? list.ListValue()->items.size() : UltraScriptTextLength(list.Text()));
        if (!InList(n, i, size)) return Value();
        return list.IsList() ? list.ListValue()->items[static_cast<size_t>(i)] : Value(UltraScriptTextPart(list.Text(), i, i + 1));
    }

    bool InList(const Node& n, int64_t i, int64_t size) {
        if (i >= 0 && i < size) return true;
        Fail(n, size == 0 ? "There is no item " + std::to_string(i) + ": the list is empty"
                          : "There is no item " + std::to_string(i) + ": the items are numbered 0 to " + std::to_string(size - 1));
        return false;
    }

    // ----- calls -----
    std::function<void(const std::string&)> Log() {
        return [this](const std::string& line) {
            if (!executor.onLog || logged > executor.limits.logLines) return;
            if (logged++ == executor.limits.logLines) executor.onLog("... and more: the output is cut off here");
            else executor.onLog(line);
        };
    }

    // Checks the arguments against what is declared and converts them.
    bool Prepare(const Node& n, const std::string& name, const std::vector<UltraScriptParameter>& parameters, bool anyNumber, std::vector<Value>& arguments) {
        const size_t required = static_cast<size_t>(std::count_if(parameters.begin(), parameters.end(), [](const auto& p) { return !p.optional; }));
        if (arguments.size() < required || (!anyNumber && arguments.size() > parameters.size())) {
            const std::string signature = UltraScriptSignature(name, parameters, anyNumber);
            std::string need;
            if (parameters.empty()) need = "takes no values";
            else if (required == parameters.size() && !anyNumber) need = "takes " + std::to_string(required) + (required == 1 ? " value" : " values");
            else if (arguments.size() < required) need = "takes at least " + std::to_string(required) + (required == 1 ? " value" : " values");
            else need = "takes at most " + std::to_string(parameters.size()) + (parameters.size() == 1 ? " value" : " values");
            Fail(n, signature + " " + need + ", not " + std::to_string(arguments.size()), "TypeError");
            return false;
        }
        for (size_t i = 0; i < arguments.size(); ++i) {
            const UltraScriptParameter& p = parameters[std::min(i, parameters.size() - 1)];
            if (p.optional && arguments[i].IsNull()) continue;
            Value converted;
            if (!p.type.Accept(arguments[i], converted)) {
                Fail(n, p.name + " of " + UltraScriptSignature(name, parameters, anyNumber) + " must be " + p.type.Describe() + ", not " + Described(arguments[i]), "TypeError");
                return false;
            }
            arguments[i] = std::move(converted);
        }
        return true;
    }

    bool Arguments(const Node& n, size_t from, std::vector<Value>& out) {
        for (size_t i = from; i < n.children.size(); ++i) {
            out.push_back(Evaluate(*n.children[i]));
            if (failed) return false;
        }
        return true;
    }

    // One command of one object, its arguments still as they were given.
    Value Command(const Node& n, const Value& object, const UltraScriptCommand& command, std::vector<Value> arguments) {
        if (!Prepare(n, command.name, command.parameters, false, arguments)) return Value();
        ++result.commandsExecuted;
        UltraScriptCall call(std::move(arguments));
        call.log = Log();
        const auto o = object.ObjectValue();
        Value v = command.run(*o, call);
        if (call.Failed()) return Fail(n, call.Message());
        return InTime(n) ? v : Value();
    }

    Value CallFunction(const Node& n) {
        if (n.flag) {                                        // inside a tell
            const std::string joint = n.names.empty() ? std::string() : n.names.front();
            std::vector<Value> arguments;
            for (const auto& ending : UltraScriptReading::EndingCommands(n))
                if (const Value* o = ToldWith(ending, false); o && CommandOf(*o, ending)->parameters.empty()) return Command(n, *o, *CommandOf(*o, ending), {});
            if (!Arguments(n, 0, arguments)) return Value();
            if (arguments.empty() && !ToldWith(n.text, false))
                if (const Value* object = ToldWith(n.text, true)) return ReadMember(n, *object);
            return Speak(n, n.text, joint, nullptr, std::move(arguments));
        }
        const auto own = functions.find(n.text);
        const UltraScriptFunction* f = own == functions.end() ? names.FindFunction(n.text) : nullptr;
        if (own == functions.end() && !f) {
            if (Find(n.text) || names.FindGlobal(n.text)) return Fail(n, n.text + " is a value, not a function");
            return Fail(n, "There is no function called " + n.text + DidYouMean(n.text, KnownNames(true)));
        }
        std::vector<Value> arguments;
        if (!Arguments(n, 0, arguments)) return Value();
        return f ? CallBuiltIn(n, *f, std::move(arguments)) : CallOwn(n, *own->second, std::move(arguments));
    }

    Value CallOwn(const Node& n, const Node& f, std::vector<Value> arguments) {
        if (arguments.size() > f.names.size())
            return Fail(n, f.text + " takes " + std::to_string(f.names.size()) + (f.names.size() == 1 ? " value" : " values") + ", not " + std::to_string(arguments.size()), "TypeError");
        if (static_cast<int>(frames.size()) > executor.limits.callDepth)
            return Fail(n, "Functions call each other more than " + std::to_string(executor.limits.callDepth) + " deep: does " + f.text + " call itself without an end?");
        Frame frame(1);
        for (size_t i = 0; i < f.names.size(); ++i)
            frame.front().push_back({ f.names[i], i < arguments.size() ? std::move(arguments[i]) : Value(), false });
        frames.push_back(std::move(frame));
        const size_t outer = toldFrom;
        toldFrom = told.size();                              // a function speaks to nothing until it says so
        const Flow flow = Do(*f.children[0]);
        toldFrom = outer;
        frames.pop_back();
        Value v = flow == Flow::Return ? std::move(returned) : Value();
        returned = Value();
        return failed ? Value() : v;
    }

    Value CallBuiltIn(const Node& n, const UltraScriptFunction& f, std::vector<Value> arguments) {
        if (!Prepare(n, f.name, f.parameters, f.anyNumber, arguments)) return Value();
        const bool library = &f - names.Functions().data() < static_cast<std::ptrdiff_t>(names.LibrarySize());
        if (!library) ++result.commandsExecuted;
        UltraScriptCall call(std::move(arguments));
        call.log = Log();
        Value v = f.run(call);
        if (call.Failed()) return Fail(n, call.Message());
        return library || InTime(n) ? v : Value();
    }

    Value CallMember(const Node& n) {
        const Value object = Evaluate(*n.children[0]);
        if (failed) return Value();
        if (object.IsNull()) return Fail(n, "There is nothing here to do ." + n.text + "() with: it is null", "TypeError");
        if (!object.IsObject()) {
            // "abc".uppercase(): the function, with the value in its place.
            const UltraScriptFunction* f = names.FindFunction(n.text);
            if (!f || f->receiver < 0) {
                std::vector<std::string> known;
                for (const auto& k : names.Functions()) if (k.receiver >= 0) known.push_back(k.name);
                return NoMember(n, object, known, n.text);
            }
            std::vector<Value> arguments;
            if (!Arguments(n, 1, arguments)) return Value();
            arguments.insert(arguments.begin() + std::min<std::ptrdiff_t>(f->receiver, static_cast<std::ptrdiff_t>(arguments.size())), object);
            return CallBuiltIn(n, *f, std::move(arguments));
        }
        const auto o = object.ObjectValue();
        const UltraScriptClass& c = o->GetScriptClass();
        const UltraScriptCommand* command = c.FindCommand(n.text);
        if (!command) {
            if (c.FindProperty(n.text)) return Fail(n, n.text + " is a property: write it without ( )");
            return NoMember(n, object, c.MemberNames(), n.text);
        }
        std::vector<Value> arguments;
        return Arguments(n, 1, arguments) ? Command(n, object, *command, std::move(arguments)) : Value();
    }

    // ----- setting -----
    bool Locate(const Node& target, Place& place) {
        place.kind = target.kind;
        if (target.kind == Kind::Name) return true;
        place.object = Evaluate(*target.children[0]);
        if (failed) return false;
        if (target.kind == Kind::Member) return true;
        if (!place.object.IsList()) {
            Fail(target, place.object.IsString() ? "The characters of a text cannot be set one by one: make a new text"
                                                 : "Only a list has items, not " + Described(place.object), "TypeError");
            return false;
        }
        const Value index = Evaluate(*target.children[1]);
        return !failed && ItemNumber(target, index, place.index);
    }

    Value ReadPlace(const Node& target, const Place& place) {
        if (place.kind == Kind::Name) return Read(target);
        if (place.kind == Kind::Member) return ReadMember(target, place.object);
        return ReadItem(target, place.object, Value(place.index));
    }

    // `own`: a variable not yet there is the function's, not the script's -
    // and one of the script stays as it is.
    void WritePlace(const Node& target, const Place& place, const Value& value, bool own = false) {
        if (place.kind == Kind::Name) {
            if (target.flag)
                if (const Value* object = ToldWith(target.text, true)) { WriteMember(target, *object, value); return; }
            Variable* v = Find(target.text);
            if (own && v && frames.size() > 1 && IsOfTheScript(v)) v = nullptr;
            if (v) {
                if (v->constant) Fail(target, target.text + " is a const: it cannot be set again");
                else v->value = value;
            } else if (names.FindGlobal(target.text)) {
                Fail(target, target.text + " belongs to the application and cannot be set");
            } else {
                (own ? frames.back() : frames.front()).front().push_back({ target.text, value, false });       // of the whole script
            }
            return;
        }
        if (place.kind == Kind::Member) { WriteMember(target, place.object, value); return; }
        auto& items = place.object.ListValue()->items;
        if (place.index == static_cast<int64_t>(items.size())) {
            Fail(target, "There is no item " + std::to_string(place.index) + " yet: add one with append(list, value)");
            return;
        }
        if (!InList(target, place.index, static_cast<int64_t>(items.size()))) return;
        if (UltraScriptListIsIn(place.object.ListValue().get(), value)) { Fail(target, "A list cannot hold itself"); return; }
        items[static_cast<size_t>(place.index)] = value;
    }

    bool IsOfTheScript(const Variable* v) const {
        const Scope& script = frames.front().front();
        return !script.empty() && v >= script.data() && v < script.data() + script.size();
    }

    void WriteMember(const Node& n, const Value& object, const Value& value) {
        if (n.flag && n.kind == Kind::Member && object.IsList() && (object.ListValue()->items.empty() || HoldsObjects(object))) {
            Each(object, [&](const Value& item) { WriteMember(n, item, value); return Value(); });       // set fill of every shape
            return;
        }
        if (object.IsNull()) { Fail(n, "There is nothing here to set ." + n.text + " of: it is null", "TypeError"); return; }
        if (!object.IsObject()) {
            Fail(n, "The parts of a " + object.TypeName() + " cannot be set one by one: make a new " + object.TypeName(), "TypeError");
            return;
        }
        const auto o = object.ObjectValue();
        const UltraScriptClass& c = o->GetScriptClass();
        const UltraScriptProperty* p = c.FindProperty(n.text);
        if (!p) {
            if (c.FindCommand(n.text)) Fail(n, n.text + " is a command, not a property: it cannot be set");
            else NoMember(n, object, c.MemberNames(), n.text);
            return;
        }
        if (!p->set) { Fail(n, n.text + " of " + object.ToText() + " can only be read"); return; }
        Value converted;
        if (!p->type.Accept(value, converted)) {
            Fail(n, n.text + " must be " + p->type.Describe() + ", not " + Described(value), "TypeError");
            return;
        }
        UltraScriptCall call;
        call.log = Log();
        p->set(*o, converted, call);
        if (call.Failed()) Fail(n, call.Message());
        else InTime(n);
    }

    Value Assign(const Node& n) {
        const Node& target = *n.children[0];
        Place place;
        if (!Locate(target, place)) return Value();
        Value before;
        if (n.text != "=") {
            before = ReadPlace(target, place);
            if (failed) return Value();
        }
        Value value = Evaluate(*n.children[1]);
        if (failed) return Value();
        if (n.text != "=") {
            value = Combine(n, n.text.substr(0, 1), before, value);
            if (failed) return Value();
        }
        WritePlace(target, place, value, n.flag);
        return failed ? Value() : value;
    }

    Value StepBy(const Node& n) {
        const Node& target = *n.children[0];
        Place place;
        if (!Locate(target, place)) return Value();
        const Value read = ReadPlace(target, place);
        if (failed) return Value();
        Value before;
        if (!UltraScriptConvert(read, Type::Number, before)) return Fail(n, "Only a number can be counted with " + n.text + ", not " + Described(read), "TypeError");
        const Value after = Calculate(n, n.text[0], before, Value(1));
        if (failed) return Value();
        WritePlace(target, place, after);
        return failed ? Value() : n.flag ? after : before;
    }

    const UltraScriptEnvironment& names;
    const UltraScriptExecutor& executor;
    uintptr_t stackStart;
    std::chrono::steady_clock::time_point started;
    std::map<std::string, const Node*> functions;
    std::vector<Frame> frames;
    std::vector<Value> told;                                 // the objects of the open tells, the innermost last
    size_t toldFrom = 0;                                     // the first of the function running
    Value returned;
    const Node* asked = nullptr;                             // the statement whose value is the script's answer
    Value reply;
    UltraScriptResult result;
    uint64_t steps = 0;
    size_t logged = 0;
    bool failed = false;
};

} // namespace

UltraScriptResult UltraScriptExecutor::Execute(const std::string& script, UltraScriptSyntax syntax) const {
    return Execute(UltraScriptParser::Parse(script, syntax));
}

UltraScriptResult UltraScriptExecutor::Execute(const UltraScriptProgram& program) const {
    if (!program.success || !program.body) {
        UltraScriptResult r;
        r.errorMessage = program.errorMessage;
        r.errorType = "SyntaxError";
        r.errorLine = program.errorLine;
        r.errorColumn = program.errorColumn;
        return r;
    }
    ScriptRun run(names, *this);
    return run.Run(*program.body);
}

} // namespace UltraCanvas

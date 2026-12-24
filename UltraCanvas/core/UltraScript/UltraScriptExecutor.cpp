// core/UltraScript/UltraScriptExecutor.cpp
// Runs an UltraScript program: see UltraScriptExecutor.h.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptExecutor.h"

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
        Value last;
        for (size_t i = 0; i < body.children.size() && !failed; ++i) {
            const Node& s = *body.children[i];
            // The script's answer: its last statement, when that is a value.
            const bool isAnswer = i + 1 == body.children.size() && IsQuestion(s.kind);
            if (isAnswer) { ++steps; last = Evaluate(s); }
            else if (Do(s) == Flow::Return) { last = returned; break; }
        }
        UltraScriptResult r = std::move(result);
        r.success = !failed;
        if (!failed) {
            r.value = last;
            if (!last.IsNull()) r.valueText = last.ToText();
        }
        r.executionTime = Seconds();
        return r;
    }

private:
    // An expression that is there for its value.
    static bool IsQuestion(Kind k) {
        switch (k) {
            case Kind::Literal: case Kind::Name: case Kind::ListOf: case Kind::Unary: case Kind::Binary: case Kind::Logical:
            case Kind::Choice: case Kind::Member: case Kind::Index: case Kind::Call: case Kind::MemberCall: return true;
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
        if (const Variable* v = Find(n.text)) return v->value;
        if (const auto* g = names.FindGlobal(n.text)) return g->value;
        if (functions.count(n.text) || names.FindFunction(n.text)) return Fail(n, n.text + " is a function: write " + n.text + "(...) to call it");
        return Fail(n, "There is no variable called " + n.text + DidYouMean(n.text, KnownNames(false)));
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
            default:
                Evaluate(n);
                return Flow::Next;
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
            case Kind::MemberCall: return CallMember(n);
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
    Value NoMember(const Node& n, const Value& object, const std::vector<std::string>& known) {
        return Fail(n, Named(object) + " has no " + n.text + DidYouMean(n.text, known));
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
                if (const auto* command = c.FindCommand(n.text))
                    return Fail(n, n.text + " is a command: write " + UltraScriptSignature(command->name, command->parameters));
                return NoMember(n, object, c.MemberNames());
            }
            UltraScriptCall call;
            call.log = Log();
            Value v = p->get(*o, call);
            return call.Failed() ? Fail(n, call.Message()) : v;
        }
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
        return NoMember(n, object, known);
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

    Value CallFunction(const Node& n) {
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
        const Flow flow = Do(*f.children[0]);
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
                return NoMember(n, object, known);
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
            return NoMember(n, object, c.MemberNames());
        }
        std::vector<Value> arguments;
        if (!Arguments(n, 1, arguments) || !Prepare(n, command->name, command->parameters, false, arguments)) return Value();
        ++result.commandsExecuted;
        UltraScriptCall call(std::move(arguments));
        call.log = Log();
        Value v = command->run(*o, call);
        if (call.Failed()) return Fail(n, call.Message());
        return InTime(n) ? v : Value();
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

    void WritePlace(const Node& target, const Place& place, const Value& value) {
        if (place.kind == Kind::Name) {
            if (Variable* v = Find(target.text)) {
                if (v->constant) Fail(target, target.text + " is a const: it cannot be set again");
                else v->value = value;
            } else if (names.FindGlobal(target.text)) {
                Fail(target, target.text + " belongs to the application and cannot be set");
            } else {
                frames.front().front().push_back({ target.text, value, false });       // of the whole script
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

    void WriteMember(const Node& n, const Value& object, const Value& value) {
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
            else NoMember(n, object, c.MemberNames());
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
        WritePlace(target, place, value);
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
    Value returned;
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

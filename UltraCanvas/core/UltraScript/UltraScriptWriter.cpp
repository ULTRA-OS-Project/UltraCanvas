// core/UltraScript/UltraScriptWriter.cpp
// Writes a script in another syntax: see UltraScriptWriter.h. In two steps:
// a program of sentences first becomes one of plain statements - every word
// settled, no tell left -, and that is written in the syntax asked for.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptWriter.h"
#include "UltraScriptReading.h"

#include <map>
#include <set>

namespace UltraCanvas {

using namespace UltraScriptReading;

namespace {

using Type = UltraScriptType;
using TypeRef = UltraScriptTypeRef;

struct Refusal { std::string message; int line = 0; };

NodePtr New(Kind kind, const Node& where, std::string text = std::string()) {
    auto n = std::make_unique<Node>();
    n->kind = kind;
    n->line = where.line;
    n->column = where.column;
    n->endLine = where.endLine;
    n->text = std::move(text);
    return n;
}

void Add(NodePtr& parent, NodePtr child) { parent->children.push_back(std::move(child)); }

NodePtr CopyOf(const Node& n) {
    auto c = New(n.kind, n, n.text);
    c->flag = n.flag;
    c->value = n.value;
    c->names = n.names;
    for (const auto& child : n.children) Add(c, child ? CopyOf(*child) : nullptr);
    return c;
}

template <class F> void Visit(const Node& n, const F& f) {
    f(n);
    for (const auto& c : n.children) if (c) Visit(*c, f);
}

bool IsText(const Node& n) { return n.kind == Kind::Literal && n.value.IsString(); }
bool IsNumber(const Node& n) { return n.kind == Kind::Literal && n.value.IsNumber(); }
bool IsWhole(const Node& n) { return n.kind == Kind::Literal && n.value.Type() == Type::Integer; }

// Whether `body` sets the variable.
bool Sets(const Node& body, const std::string& name) {
    bool sets = false;
    Visit(body, [&](const Node& n) {
        if ((n.kind == Kind::Assign || n.kind == Kind::Step) && n.children[0]->kind == Kind::Name && n.children[0]->text == name) sets = true;
        if ((n.kind == Kind::Declare || n.kind == Kind::ForEach) && n.text == name) sets = true;
    });
    return sets;
}

// ===== WHAT IS KNOWN OF A VALUE =====
// From what the script finds - its globals, the types properties and commands
// declare - and what it puts into its variables. Any where that says nothing.
class Knowledge {
public:
    explicit Knowledge(const UltraScriptEnvironment& environment) : names(environment) {}

    const UltraScriptClass* ClassOf(const TypeRef& type) const {
        if (type.type != Type::Object && type.type != Type::List) return nullptr;
        for (const auto* c : names.Classes()) if (c->Name() == type.className) return c;
        for (const auto& g : names.Globals())
            if (g.value.IsObject() && g.value.ObjectValue()->GetScriptClass().Name() == type.className) return &g.value.ObjectValue()->GetScriptClass();
        return nullptr;
    }

    TypeRef TypeOf(const Node& n) const {
        switch (n.kind) {
            case Kind::Literal: return n.value.Type();
            case Kind::ListOf: return Type::List;
            case Kind::Logical: case Kind::Choice: case Kind::Assign: return Type::Any;
            case Kind::Unary: return n.text == "!" ? Type::Boolean : Type::Number;
            case Kind::Binary: return n.text == "+" ? TypeRef(Type::Any) : n.text.find_first_of("=<>!") != std::string::npos ? TypeRef(Type::Boolean) : TypeRef(Type::Number);
            case Kind::Name: {
                const auto v = variables.find(n.text);
                if (v != variables.end()) return v->second;
                const auto* g = names.FindGlobal(n.text);
                if (!g) return Type::Any;
                return g->value.IsObject() ? TypeRef::Object(g->value.ObjectValue()->GetScriptClass().Name()) : TypeRef(g->value.Type());
            }
            case Kind::Index: return ItemOf(TypeOf(*n.children[0]));
            case Kind::Member: {
                const auto* c = ClassOf(ObjectType(*n.children[0]));
                const auto* p = c ? c->FindProperty(n.text) : nullptr;
                return p ? p->type : TypeRef(Type::Any);
            }
            case Kind::MemberCall: {
                const auto* c = CommandOf(ObjectType(*n.children[0]), n.text);
                return c ? c->result : FunctionType(n.text, n.children);
            }
            case Kind::Call: return FunctionType(n.text, n.children);
            default: return Type::Any;
        }
    }

    static TypeRef ItemOf(const TypeRef& list) { return list.type == Type::List && !list.className.empty() ? TypeRef::Object(list.className) : TypeRef(Type::Any); }

    const UltraScriptCommand* CommandOf(const TypeRef& type, const std::string& name) const {
        const auto* c = type.type == Type::Object ? ClassOf(type) : nullptr;
        return c ? c->FindCommand(name) : nullptr;
    }
    const UltraScriptProperty* PropertyOf(const TypeRef& type, const std::string& name) const {
        const auto* c = type.type == Type::Object ? ClassOf(type) : nullptr;
        return c ? c->FindProperty(name) : nullptr;
    }

    // Of an object nothing is known of: what any class has under that name.
    std::vector<const UltraScriptClass*> Classes() const {
        std::vector<const UltraScriptClass*> all = names.Classes();
        for (const auto& g : names.Globals()) {
            if (!g.value.IsObject()) continue;
            const auto* c = &g.value.ObjectValue()->GetScriptClass();
            if (std::find(all.begin(), all.end(), c) == all.end()) all.push_back(c);
        }
        return all;
    }
    const UltraScriptCommand* AnyCommand(const std::string& name) const {
        for (const auto* c : Classes()) if (const auto* command = c->FindCommand(name)) return command;
        return nullptr;
    }
    const UltraScriptProperty* AnyProperty(const std::string& name) const {
        for (const auto* c : Classes()) if (const auto* p = c->FindProperty(name)) return p;
        return nullptr;
    }

    static bool IsUnknown(const TypeRef& type) { return type.type == Type::Any || (type.type == Type::Object && type.className.empty()); }

    void Learn(const std::string& variable, const TypeRef& type) {
        const auto v = variables.find(variable);
        if (v == variables.end() || v->second.type == Type::Void) variables[variable] = type;
        else if (type.type != Type::Void && (v->second.type != type.type || v->second.className != type.className)) v->second = Type::Any;
    }
    // What a statement of plain ones says about variables.
    void See(const Node& n) {
        if (n.kind == Kind::Declare) Learn(n.text, n.children[0] ? TypeOf(*n.children[0]) : TypeRef(Type::Void));
        else if (n.kind == Kind::Assign && n.children[0]->kind == Kind::Name) Learn(n.children[0]->text, n.text == "=" ? TypeOf(*n.children[1]) : TypeRef(Type::Any));
        else if (n.kind == Kind::ForEach) Learn(n.text, ItemOf(TypeOf(*n.children[0])));
        else if (n.kind == Kind::Function) for (const auto& p : n.names) Learn(p, Type::Any);
    }
    bool IsVariable(const std::string& name) const { return variables.count(name) > 0; }

    const UltraScriptEnvironment& names;

private:
    TypeRef ObjectType(const Node& n) const { return TypeOf(n); }
    TypeRef FunctionType(const std::string& name, const std::vector<NodePtr>& values) const {
        if ((name == "first" || name == "last" || name == "item") && !values.empty()) return ItemOf(TypeOf(*values[0]));
        if ((name == "slice" || name == "reverse" || name == "sort") && !values.empty()) return TypeOf(*values[0]);
        const auto* f = names.FindFunction(name);
        return f ? f->result : TypeRef(Type::Any);
    }

    std::map<std::string, TypeRef> variables;
};

// ===== SENTENCES AS PLAIN STATEMENTS =====
// Settles what the executor finds out while it runs: whose a word is.
class Settler {
public:
    explicit Settler(const UltraScriptEnvironment& names) : known(names) {}

    NodePtr Program(const Node& body) {
        Visit(body, [&](const Node& n) {
            if (n.kind == Kind::Function) { functions.insert(n.text); used.insert(n.names.begin(), n.names.end()); }
            if (n.kind != Kind::Member && n.kind != Kind::MemberCall && !n.text.empty()) used.insert(n.text);
        });
        FindVariables(body, false);
        scopes.emplace_back();
        auto b = New(Kind::Block, body);
        Statements(body, b);
        return b;
    }

private:
    struct Told { NodePtr object; TypeRef type; };
    struct Scope { std::set<std::string> declared, wide; int depth = 0; bool function = false; };

    void FindVariables(const Node& n, bool inTell) {
        if (n.kind == Kind::Assign && n.children[0]->kind == Kind::Name && (!inTell || !n.children[0]->flag || !(known.AnyProperty(n.children[0]->text)))) variables.insert(n.children[0]->text);
        if (n.kind == Kind::ForEach || n.kind == Kind::Declare) variables.insert(n.text);
        if (n.kind == Kind::Function) for (const auto& p : n.names) variables.insert(p);
        for (const auto& c : n.children) if (c) FindVariables(*c, inTell || n.kind == Kind::Tell);
    }

    [[noreturn]] static void Refuse(const Node& where, const std::string& message) { throw Refusal{ message, where.line }; }

    std::string Unique(const std::string& wanted) {
        std::string name = wanted;
        for (int i = 2; used.count(name) || known.names.FindGlobal(name) || known.names.FindFunction(name) || IsModernReserved(name); ++i) name = wanted + std::to_string(i);
        used.insert(name);
        return name;
    }

    // ----- whose word it is -----
    bool HasProperty(const TypeRef& t, const std::string& name, bool guess) const {
        return known.PropertyOf(t, name) || (guess && Knowledge::IsUnknown(t) && known.AnyProperty(name) && !variables.count(name));
    }
    bool HasCommand(const TypeRef& t, const std::string& name, bool guess) const {
        return !name.empty() && (known.CommandOf(t, name) || (guess && Knowledge::IsUnknown(t) && known.AnyCommand(name)));
    }
    const Told* ToldWith(const std::string& name, bool property) const {
        for (size_t i = told.size(); i > toldFrom; --i)
            if (property ? HasProperty(told[i - 1].type, name, true) : HasCommand(told[i - 1].type, name, true)) return &told[i - 1];
        return nullptr;
    }

    NodePtr MemberOf(const Node& where, NodePtr object, const std::string& name) {
        auto m = New(Kind::Member, where, name);
        Add(m, std::move(object));
        return m;
    }
    NodePtr CallOf(const Node& where, NodePtr object, const std::string& name, std::vector<NodePtr> values) {
        auto c = New(object ? Kind::MemberCall : Kind::Call, where, name);
        if (object) Add(c, std::move(object));
        for (auto& v : values) Add(c, std::move(v));
        return c;
    }
    NodePtr NameNode(const Node& where, const std::string& name) { return New(Kind::Name, where, name); }

    bool IsKnownName(const std::string& name) const { return variables.count(name) || known.names.FindGlobal(name); }

    // Of "shape n", read as one name: n is a variable and shapeN is nothing.
    bool SplitsAtLast(const Node& n) const {
        return n.names.size() > 1 && (IsKnownName(n.names.back()) || (n.kind == Kind::Name && ToldWith(n.names.back(), true)));
    }
    NodePtr LastWord(const Node& n) {
        Node last;
        last.kind = Kind::Name;
        last.line = n.line;
        last.column = n.column;
        last.text = n.names.back();
        last.flag = n.kind == Kind::Name && n.flag;
        return ReadName(last);
    }
    static std::string WithoutLast(const Node& n) { return JoinWords(n.names, 0, n.names.size() - 1); }

    // ----- expressions -----
    std::vector<NodePtr> Values(const Node& n, size_t from) {
        std::vector<NodePtr> v;
        for (size_t i = from; i < n.children.size(); ++i) v.push_back(Value(*n.children[i]));
        return v;
    }

    NodePtr ReadName(const Node& n) {
        if (n.flag) {
            if (n.text == "it") return CopyOf(*told.back().object);
            if (const Told* t = ToldWith(n.text, true)) return MemberOf(n, CopyOf(*t->object), n.text);
            if (!IsKnownName(n.text)) if (const Told* t = ToldWith(n.text, false)) return CallOf(n, CopyOf(*t->object), n.text, {});
        }
        if (!IsKnownName(n.text) && SplitsAtLast(n)) {
            return Speak(n, WithoutLast(n), "", LastWord(n), {}, nullptr);
        }
        return NameNode(n, n.text);
    }

    NodePtr ReadMember(const Node& n, NodePtr object) {
        const TypeRef t = known.TypeOf(*object);
        const std::string& name = n.text;
        if (!n.flag) return MemberOf(n, std::move(object), name);
        if (t.type == Type::List && name != "length" && name != "count" && (t.className.empty() ? known.AnyProperty(name) != nullptr : known.PropertyOf(Knowledge::ItemOf(t), name) != nullptr))
            Refuse(n, "The " + name + " of every object of a list is a sentence only: go through the list with repeat");
        if (HasProperty(t, name, true)) return MemberOf(n, std::move(object), name);
        if (HasCommand(t, name, true)) return CallOf(n, std::move(object), name, {});
        if (SplitsAtLast(n) && HasCommand(t, WithoutLast(n), true)) {
            std::vector<NodePtr> v;
            v.push_back(LastWord(n));
            return CallOf(n, std::move(object), WithoutLast(n), std::move(v));
        }
        return MemberOf(n, std::move(object), name);
    }

    NodePtr Value(const Node& n) {
        switch (n.kind) {
            case Kind::Name: return ReadName(n);
            case Kind::Member: return ReadMember(n, Value(*n.children[0]));
            case Kind::Call: {
                for (const auto& ending : UltraScriptReading::EndingCommands(n))
                    if (const Told* t = ToldWith(ending, false); t && TakesNothing(known.TypeOf(*t->object), ending)) return CallOf(n, CopyOf(*t->object), ending, {});
                auto values = Values(n, 0);
                if (!n.flag) return CallOf(n, nullptr, n.text, std::move(values));
                if (values.empty() && !ToldWith(n.text, false)) if (const Told* t = ToldWith(n.text, true)) return MemberOf(n, CopyOf(*t->object), n.text);
                return Speak(n, n.text, n.names.empty() ? std::string() : n.names.front(), nullptr, std::move(values), nullptr);
            }
            case Kind::MemberCall:
                if (n.flag) return Sentence(n, nullptr);
                return CallOf(n, Value(*n.children[0]), n.text, Values(n, 1));
            case Kind::Make: return Makes(n);
            case Kind::IsWhat: {
                auto left = Value(*n.children[0]);
                const TypeRef t = known.TypeOf(*left);
                if (HasProperty(t, n.text, true)) return MemberOf(n, std::move(left), n.text);
                auto same = New(Kind::Binary, n, "==");
                Add(same, std::move(left));
                Node word;
                word.kind = Kind::Name;
                word.line = n.line;
                word.column = n.column;
                word.text = n.text;
                word.flag = n.flag;
                Add(same, ReadName(word));
                return same;
            }
            default: {
                auto c = New(n.kind, n, n.text);
                c->value = n.value;
                c->flag = n.flag;
                c->names = n.names;
                for (const auto& child : n.children) Add(c, child ? Value(*child) : nullptr);
                return c;
            }
        }
    }

    // make new layer: newLayer, when what it is made in has that.
    NodePtr Makes(const Node& n) {
        const std::string words[] = { n.flag ? JoinWords({ "new", n.text }) : std::string(), n.text };
        if (n.children[0]) {
            auto object = Value(*n.children[0]);
            const TypeRef t = known.TypeOf(*object);
            for (const auto& w : words) if (!w.empty() && HasCommand(t, w, true)) return CallOf(n, std::move(object), w, Values(n, 1));
            return CallOf(n, std::move(object), n.text, Values(n, 1));
        }
        for (const auto& w : words) {
            if (w.empty()) continue;
            if (const Told* t = ToldWith(w, false)) return CallOf(n, CopyOf(*t->object), w, Values(n, 1));
            if (functions.count(w) || known.names.FindFunction(w)) return CallOf(n, nullptr, w, Values(n, 1));
        }
        return CallOf(n, nullptr, n.text, Values(n, 1));
    }

    bool TakesNothing(const TypeRef& t, const std::string& command) const {
        const auto* c = known.CommandOf(t, command);
        if (!c && Knowledge::IsUnknown(t)) c = known.AnyCommand(command);
        return c && c->parameters.empty();
    }

    // ----- sentences -----
    // `statements`: where a command to every object of a list goes, as a loop.
    // Without it that is refused.
    NodePtr Sentence(const Node& n, NodePtr* statements) {
        const Node& what = *n.children[0];
        const std::string joint = n.names.empty() ? std::string() : n.names.front();
        const std::string joined = what.flag && (what.kind == Kind::Member || what.kind == Kind::Name) && what.text != "it" ? JoinWords({ n.text, what.text }) : std::string();
        NodePtr object;
        if (what.kind == Kind::Member && what.flag) {
            auto owner = Value(*what.children[0]);
            const TypeRef t = known.TypeOf(*owner);
            if (HasCommand(t, joined, true)) return CallOf(n, std::move(owner), joined, Values(n, 1));
            if (n.children.size() == 1 && HasProperty(t, joined, true)) return MemberOf(n, std::move(owner), joined);
            object = ReadMember(what, std::move(owner));
        } else {
            if (const Told* t = joined.empty() ? nullptr : ToldWith(joined, false)) return CallOf(n, CopyOf(*t->object), joined, Values(n, 1));
            object = Value(what);
        }
        for (const auto& ending : UltraScriptReading::EndingCommands(n)) {
            const TypeRef t = known.TypeOf(*object);
            if (TakesNothing(t, ending)) return CallOf(n, std::move(object), ending, {});
            if (t.type == Type::List && TakesNothing(Knowledge::ItemOf(t), ending)) return ToEvery(n, ending, std::move(object), {}, statements);
        }
        return Speak(n, n.text, joint, std::move(object), Values(n, 1), statements);
    }

    NodePtr Speak(const Node& n, const std::string& verb, const std::string& joint, NodePtr object, std::vector<NodePtr> values, NodePtr* statements) {
        const std::string kind = joint.empty() || values.size() != 1 ? std::string() : known.TypeOf(*values.front()).className;
        const std::string verbs[] = { kind.empty() || known.TypeOf(*values.front()).type != Type::Object ? std::string() : JoinWords({ verb, joint, kind }),
                                      joint.empty() ? std::string() : JoinWords({ verb, joint }), verb };
        if (object) {
            const TypeRef t = known.TypeOf(*object);
            for (const auto& v : verbs) if (HasCommand(t, v, false)) return CallOf(n, std::move(object), v, std::move(values));
            const Told* t2 = nullptr;
            for (const auto& v : verbs) if (!t2 && !v.empty()) t2 = ToldWith(v, false);
            const bool elsewhere = t2 || functions.count(verb) || known.names.FindFunction(verb);
            if (t.type == Type::List) {
                for (const auto& v : verbs) {
                    const bool its = !v.empty() && (t.className.empty() ? !elsewhere && known.AnyCommand(v) : known.CommandOf(Knowledge::ItemOf(t), v) != nullptr);
                    if (its) return ToEvery(n, v, std::move(object), std::move(values), statements);
                }
            } else if (!elsewhere) {
                for (const auto& v : verbs) if (HasCommand(t, v, true)) return CallOf(n, std::move(object), v, std::move(values));
            }
        }
        for (const auto& v : verbs) {
            const Told* t = v.empty() ? nullptr : ToldWith(v, false);
            if (!t) continue;
            if (object) values.insert(values.begin(), std::move(object));
            return CallOf(n, CopyOf(*t->object), v, std::move(values));
        }
        const auto* library = functions.count(verb) ? nullptr : known.names.FindFunction(verb);
        if (object && (library || functions.count(verb))) {
            const size_t place = library && library->receiver > 0 ? std::min(static_cast<size_t>(library->receiver), values.size()) : 0;
            values.insert(values.begin() + static_cast<std::ptrdiff_t>(place), std::move(object));
        }
        return CallOf(n, std::move(object), verb, std::move(values));
    }

    NodePtr ToEvery(const Node& n, const std::string& command, NodePtr list, std::vector<NodePtr> values, NodePtr* statements) {
        if (!statements) Refuse(n, "What " + n.text + " answers for every object of a list is a sentence only: go through the list with repeat");
        const std::string item = ItemName(*list);
        auto loop = New(Kind::ForEach, n, item);
        Add(loop, std::move(list));
        known.See(*loop);
        auto body = New(Kind::Block, n);
        Add(body, CallOf(n, NameNode(n, item), command, std::move(values)));
        Add(loop, std::move(body));
        used.erase(item);
        Add(*statements, std::move(loop));
        return nullptr;
    }

    // shapes: shape.
    std::string ItemName(const Node& list) {
        std::string name = list.kind == Kind::Member || list.kind == Kind::Name ? list.text : std::string();
        for (const char* noun : { "shape", "layer", "page", "window" }) if (name == PluralOf(noun)) return Unique(noun);
        if (name.size() > 3 && name.back() == 's' && name[name.size() - 2] != 's') return Unique(name.substr(0, name.size() - 1));
        return Unique("one");
    }

    // ----- statements -----
    void Statements(const Node& block, NodePtr& out) {
        for (const auto& s : block.children) if (s) Statement(*s, out);
        out->endLine = block.endLine;
    }

    NodePtr Inner(const Node& block) {
        auto b = New(Kind::Block, block);
        ++scopes.back().depth;
        Statements(block, b);
        --scopes.back().depth;
        return b;
    }

    void Put(NodePtr& out, NodePtr statement) {
        known.See(*statement);
        Add(out, std::move(statement));
    }

    void Statement(const Node& n, NodePtr& out) {
        switch (n.kind) {
            case Kind::Tell: Tell(n, out); return;
            case Kind::Assign: Set(n, out); return;
            case Kind::Several: for (const auto& d : n.children) Statement(*d, out); return;
            case Kind::Declare: {
                auto d = New(Kind::Declare, n, n.text);
                Scope& scope = scopes.back();
                d->names.push_back(scope.depth == 0 ? "let" : "var");
                Add(d, n.children[0] ? Value(*n.children[0]) : nullptr);
                scope.declared.insert(n.text);
                Put(out, std::move(d));
                return;
            }
            case Kind::If: {
                auto c = New(Kind::If, n);
                Add(c, Value(*n.children[0]));
                Add(c, Inner(*n.children[1]));
                if (!n.children[2]) Add(c, nullptr);
                else if (n.children[2]->kind == Kind::Block) Add(c, Inner(*n.children[2]));
                else {                                           // else if
                    auto holder = New(Kind::Block, *n.children[2]);
                    ++scopes.back().depth;
                    Statement(*n.children[2], holder);
                    --scopes.back().depth;
                    Add(c, std::move(holder->children.front()));
                }
                Add(out, std::move(c));
                return;
            }
            case Kind::While: {
                auto c = New(Kind::While, n);
                Add(c, Value(*n.children[0]));
                Add(c, Inner(*n.children[1]));
                Add(out, std::move(c));
                return;
            }
            case Kind::ForEach: {
                auto c = New(Kind::ForEach, n, n.text);
                Add(c, Value(*n.children[0]));
                known.See(*c);
                const bool there = scopes.back().declared.count(n.text) > 0;
                scopes.back().declared.insert(n.text);
                Add(c, Inner(*n.children[1]));
                if (!there) scopes.back().declared.erase(n.text);
                Add(out, std::move(c));
                return;
            }
            case Kind::Function: {
                auto f = New(Kind::Function, n, n.text);
                f->names = n.names;
                known.See(*f);
                scopes.emplace_back();
                scopes.back().function = true;
                scopes.back().declared.insert(n.names.begin(), n.names.end());
                const size_t outer = toldFrom;
                toldFrom = told.size();
                auto body = New(Kind::Block, *n.children[0]);
                Statements(*n.children[0], body);
                toldFrom = outer;
                scopes.pop_back();
                Add(f, std::move(body));
                Add(out, std::move(f));
                return;
            }
            case Kind::MemberCall:
                if (n.flag) { if (auto s = Sentence(n, &out)) Add(out, std::move(s)); return; }
                break;
            case Kind::Block: Add(out, Inner(n)); return;
            default: break;
        }
        Add(out, Value(n));
    }

    void Tell(const Node& n, NodePtr& out) {
        auto object = Value(*n.children[0]);
        const TypeRef t = known.TypeOf(*object);
        const Node& body = *n.children[1];
        if (t.type == Type::List) {
            Visit(body, [&](const Node& s) { if (s.kind == Kind::Break || s.kind == Kind::Continue) Refuse(s, "Leaving a repeat from a tell to a whole list is a sentence only"); });
            const std::string item = ItemName(*object);
            auto loop = New(Kind::ForEach, n, item);
            Add(loop, std::move(object));
            known.See(*loop);
            told.push_back({ NameNode(n, item), Knowledge::ItemOf(t) });
            Add(loop, Inner(body));
            told.pop_back();
            used.erase(item);
            Add(out, std::move(loop));
            return;
        }
        if (object->kind != Kind::Name || Sets(body, object->text)) {
            const std::string name = Unique("target");
            auto d = New(Kind::Declare, n, name);
            d->flag = true;
            d->names.push_back("const");
            d->endLine = n.line;
            Add(d, std::move(object));
            Put(out, std::move(d));
            object = NameNode(n, name);
        }
        told.push_back({ std::move(object), t });
        for (const auto& s : body.children) if (s) Statement(*s, out);
        told.pop_back();
    }

    void Set(const Node& n, NodePtr& out) {
        const Node& target = *n.children[0];
        const auto assign = [&](NodePtr place, NodePtr value) {
            auto a = New(Kind::Assign, n, "=");
            Add(a, std::move(place));
            Add(a, std::move(value));
            return a;
        };
        if (target.kind == Kind::Name) {
            if (const Told* t = target.flag ? ToldWith(target.text, true) : nullptr) {
                Add(out, assign(MemberOf(target, CopyOf(*t->object), target.text), Value(*n.children[1])));
                return;
            }
            Scope& scope = scopes.back();
            auto value = Value(*n.children[1]);
            const bool fresh = n.flag && !scope.declared.count(target.text) && !known.names.FindGlobal(target.text);
            if (fresh && (scope.depth == 0 || scope.function)) {
                // One of a function set first inside a block is the function's all the same: var.
                const bool wide = scope.depth > 0 || scope.wide.count(target.text);
                auto d = New(Kind::Declare, n, target.text);
                d->names.push_back(wide ? "var" : "let");
                Add(d, std::move(value));
                (wide ? scope.wide : scope.declared).insert(target.text);
                Put(out, std::move(d));
                return;
            }
            if (n.flag) scope.declared.insert(target.text);
            Put(out, assign(NameNode(target, target.text), std::move(value)));
            return;
        }
        auto object = Value(*target.children[0]);
        const TypeRef t = known.TypeOf(*object);
        if (target.kind == Kind::Member && target.flag && t.type == Type::List) {
            const std::string item = ItemName(*object);
            auto loop = New(Kind::ForEach, n, item);
            Add(loop, std::move(object));
            known.See(*loop);
            auto body = New(Kind::Block, n);
            Add(body, assign(MemberOf(target, NameNode(n, item), target.text), Value(*n.children[1])));
            Add(loop, std::move(body));
            used.erase(item);
            Add(out, std::move(loop));
            return;
        }
        NodePtr place;
        if (target.kind == Kind::Member) place = MemberOf(target, std::move(object), target.text);
        else {
            place = New(Kind::Index, target);
            Add(place, std::move(object));
            Add(place, Value(*target.children[1]));
        }
        Add(out, assign(std::move(place), Value(*n.children[1])));
    }

    Knowledge known;
    std::set<std::string> variables, functions, used;
    std::vector<Told> told;
    size_t toldFrom = 0;
    std::vector<Scope> scopes;
};

// ===== WRITING =====

std::string Quoted(const std::string& text) {
    std::string q = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') { q += '\\'; q += c; }
        else if (c == '\n') q += "\\n";
        else if (c == '\t') q += "\\t";
        else if (c == '\r') q += "\\r";
        else q += c;
    }
    return q + "\"";
}

std::string LiteralText(const Node& n) {
    if (n.value.IsString()) return Quoted(n.value.Text());
    if (n.value.IsNull()) return "null";
    return n.value.IsNumber() && !n.text.empty() ? n.text : n.value.ToText();
}

bool IsNegative(const Node& n) { return n.kind == Kind::Literal && n.value.IsNumber() && LiteralText(n)[0] == '-'; }

// What both writers share: lines, indentation, comments and blank lines.
class Page {
public:
    Page(const UltraScriptProgram& program, std::string sign, const UltraScriptEnvironment& names)
        : known(names), comments(program.comments), empty(program.emptyLines), marker(std::move(sign)) {}
    virtual ~Page() = default;

    std::string Write(const Node& body) {
        Visit(body, [this](const Node& n) {
            known.See(n);
            if (n.kind == Kind::Function) functions.insert(n.text);
            if (!n.text.empty()) used.insert(n.text);
            for (const auto& w : n.names) used.insert(w);
        });
        Statements(body);
        Before(body.endLine + 1, false);
        return text;
    }

protected:
    virtual void Statements(const Node& block) = 0;

    [[noreturn]] static void Refuse(const Node& where, const std::string& message) { throw Refusal{ message, where.line }; }

    void Line(const std::string& line) { text += std::string(static_cast<size_t>(indent) * 4, ' ') + line + "\n"; blockStart = false; }

    // The comments in front of a line of the script it was, and one empty
    // line where there were some.
    void Before(int line, bool gap = true) {
        for (; next < comments.size() && comments[next].line < line; ++next) {
            Gap(comments[next].line);
            Line(marker + Spaced(comments[next].text));
            lastLine = comments[next].line;
        }
        if (gap) Gap(line);
    }
    void Gap(int line) {
        const auto e = std::upper_bound(empty.begin(), empty.end(), lastLine);
        if (!blockStart && lastLine > 0 && e != empty.end() && *e < line) text += "\n";
        lastLine = std::max(lastLine, line);
    }
    // The comment that stands behind the line just written.
    void Behind(int line) {
        if (next >= comments.size() || comments[next].line != line || comments[next].alone || text.empty()) return;
        text.pop_back();
        text += "    " + marker + Spaced(comments[next++].text) + "\n";
    }
    static std::string Spaced(const std::string& comment) { return comment.empty() || comment[0] == ' ' || comment[0] == '\t' ? comment : " " + comment; }

    void Open() { ++indent; blockStart = true; }
    void Close() { --indent; blockStart = false; }

    std::string Unique(const std::string& wanted) {
        std::string name = wanted;
        for (int i = 2; used.count(name) || known.names.FindGlobal(name) || known.names.FindFunction(name); ++i) name = wanted + std::to_string(i);
        used.insert(name);
        return name;
    }

    Knowledge known;
    std::set<std::string> functions, used;
    std::string text;
    int indent = 0;

private:
    const std::vector<UltraScriptComment>& comments;
    const std::vector<int>& empty;
    size_t next = 0;
    std::string marker;
    int lastLine = 0;
    bool blockStart = true;
};

// ----- Modern -----
class ModernPage : public Page {
public:
    using Page::Page;

private:
    void Statements(const Node& block) override { for (const auto& s : block.children) if (s) Statement(*s); }

    void Braces(const Node& body, const std::string& behind = "}") {
        Open();
        if (body.kind == Kind::Block) { Statements(body); Before(body.endLine, false); }
        else Statement(body);
        Close();
        Line(behind);
    }

    void Head(const std::string& line, const Node& n) { Line(line); Behind(n.line); }

    void Statement(const Node& n) {
        Before(n.line);
        switch (n.kind) {
            case Kind::Block: Head("{", n); Braces(n); break;
            case Kind::If: IfOf(n); break;
            case Kind::While: Head("while (" + Value(*n.children[0]) + ") {", n); Braces(*n.children[1]); break;
            case Kind::For: {
                const auto part = [this](const NodePtr& p) { return !p ? std::string() : p->kind == Kind::Declare || p->kind == Kind::Several ? Declared(*p) : Value(*p, -1); };
                const std::string start = part(n.children[0]), condition = part(n.children[1]), step = part(n.children[2]);
                Head("for (" + start + ";" + (condition.empty() ? "" : " ") + condition + ";" + (step.empty() ? "" : " ") + step + ") {", n);
                Braces(*n.children[3]);
                break;
            }
            case Kind::ForEach: Head("for (" + NameText(n.text) + " in " + Value(*n.children[0]) + ") {", n); Braces(*n.children[1]); break;
            case Kind::Function: {
                std::string names;
                for (const auto& p : n.names) names += (names.empty() ? "" : ", ") + NameText(p);
                Head("function " + NameText(n.text) + "(" + names + ") {", n);
                Braces(*n.children[0]);
                break;
            }
            case Kind::Declare: case Kind::Several: Head(Declared(n) + ";", n); break;
            case Kind::Break: Head("break;", n); break;
            case Kind::Continue: Head("continue;", n); break;
            case Kind::Return: Head(n.children[0] ? "return " + Value(*n.children[0]) + ";" : "return;", n); break;
            default: Head(Value(n, -1) + ";", n); break;
        }
        Gap(n.endLine);
    }

    void IfOf(const Node& n) {
        Head("if (" + Value(*n.children[0]) + ") {", n);
        for (const Node* at = &n; ; at = at->children[2].get()) {
            const Node* other = at->children[2].get();
            if (!other) { Braces(*at->children[1]); return; }
            if (other->kind != Kind::If) { Braces(*at->children[1], "} else {"); Braces(*other); return; }
            Braces(*at->children[1], "} else if (" + Value(*other->children[0]) + ") {");
        }
    }

    std::string Declared(const Node& n) {
        if (n.kind != Kind::Several) return (n.names.empty() ? "let" : n.names.front()) + " " + One(n);
        std::string line;
        for (const auto& d : n.children) line += line.empty() ? Declared(*d) : ", " + One(*d);
        return line;
    }
    std::string One(const Node& d) { return NameText(d.text) + (d.children[0] ? " = " + Value(*d.children[0]) : std::string()); }

    std::string NameText(const std::string& name) {
        if (!IsModernReserved(name)) return name;
        auto& other = renamed[name];
        if (other.empty()) other = Unique(name + "1");
        return other;
    }

    std::string Values(const Node& n, size_t from) {
        std::string list;
        for (size_t i = from; i < n.children.size(); ++i) list += (i > from ? ", " : "") + Value(*n.children[i]);
        return list;
    }

    // `least`: how strongly it has to hold together without brackets.
    std::string Value(const Node& n, int least = 0) {
        int own = 8;
        std::string e;
        switch (n.kind) {
            case Kind::Literal: e = LiteralText(n); if (IsNegative(n)) own = 7; break;
            case Kind::Name: e = NameText(n.text); break;
            case Kind::ListOf: e = "[" + Values(n, 0) + "]"; break;
            case Kind::Unary: {
                own = 7;
                const std::string inner = Value(*n.children[0], 7);
                e = n.text + (inner[0] == n.text[0] && n.text != "!" ? "(" + inner + ")" : inner);
                break;
            }
            case Kind::Binary: case Kind::Logical: {
                const std::string& s = n.text;
                own = s == "||" ? 1 : s == "&&" ? 2 : s == "==" || s == "!=" ? 3 : s[0] == '<' || s[0] == '>' ? 4 : s == "+" || s == "-" ? 5 : 6;
                e = Value(*n.children[0], own) + " " + s + " " + Value(*n.children[1], own + 1);
                break;
            }
            case Kind::Choice: own = 0; e = Value(*n.children[0], 1) + " ? " + Value(*n.children[1]) + " : " + Value(*n.children[2]); break;
            case Kind::Member: e = Object(*n.children[0]) + "." + n.text; break;
            case Kind::Index: e = Object(*n.children[0]) + "[" + Value(*n.children[1]) + "]"; break;
            case Kind::Call: e = NameText(n.text) + "(" + Values(n, 0) + ")"; break;
            case Kind::MemberCall: e = Object(*n.children[0]) + "." + n.text + "(" + Values(n, 1) + ")"; break;
            case Kind::Assign: own = -1; e = Value(*n.children[0], 8) + " " + n.text + " " + Value(*n.children[1], -1); break;
            case Kind::Step: own = 7; e = n.flag ? n.text + Value(*n.children[0], 8) : Value(*n.children[0], 8) + n.text; break;
            default: Refuse(n, "This cannot be written in Modern");
        }
        return own < least ? "(" + e + ")" : e;
    }

    // In front of a dot or a [. 5.length would be read as a number.
    std::string Object(const Node& n) { return IsNumber(n) ? "(" + LiteralText(n) + ")" : Value(n, 8); }

    std::map<std::string, std::string> renamed;
};

// ----- Natural and Classic -----
class SentencePage : public Page {
public:
    SentencePage(const UltraScriptProgram& program, const UltraScriptEnvironment& names, bool inTells) : Page(program, "--", names), classic(inTells) { scopes.emplace_back(); }

private:
    enum Strength { kOr, kAnd, kNot, kCompare, kJoin, kSum, kProduct, kSign, kReference };
    struct Told { std::string name; TypeRef type; };

    // ----- names -----
    // Whether, inside the open tells, the word would mean the object told.
    bool IsTheirs(const std::string& word) const {
        return std::any_of(told.begin(), told.end(), [&](const Told& t) {
            if (Knowledge::IsUnknown(t.type)) return known.AnyProperty(word) || known.AnyCommand(word);
            return known.PropertyOf(t.type, word) || known.CommandOf(t.type, word);
        });
    }
    static std::string Bare(const std::string& name) { return IsEnglishReserved(name) || name == "number" ? "|" + name + "|" : name; }

    std::string NameText(const std::string& name) const {
        std::string written = name;
        for (auto s = scopes.rbegin(); s != scopes.rend(); ++s) {
            const auto v = s->names.find(name);
            if (v != s->names.end()) { written = v->second; break; }
            if (s->function) break;
        }
        if (written == "_") written = "one";
        return (IsTheirs(written) ? "my " : "") + Bare(written);
    }

    // lineWidth: line width - unless a word of it is one of the language.
    static std::string MemberText(const std::string& name) {
        const auto words = SplitWords(name);
        static const std::set<std::string> begin = { "first", "second", "third", "last", "every", "number", "item", "items", "character", "characters", "make", "missing", "get", "copy", "append" };
        if (words.size() < 2 || begin.count(words[0])) return Bare(name);
        std::string text;
        for (const auto& w : words) {
            if (IsEnglishReserved(w) || w == "starts" || w == "begins" || w == "ends" || w == "else") return name;
            text += (text.empty() ? "" : " ") + w;
        }
        return text;
    }

    bool IsTold(const Node& object) const { return !told.empty() && object.kind == Kind::Name && object.text == told.back().name; }
    // " of sun"; nothing for the object told.
    std::string Of(const Node& object) { return IsTold(object) ? std::string() : " of " + Value(object, kReference); }

    struct Scope { std::map<std::string, std::string> names; bool function = false; };
    // A variable declared in a block: one of its own there, but in sentences
    // the function's - under another name where that one is taken.
    void Declare(const std::string& name) {
        if (scopes.back().names.count(name)) return;
        bool taken = false;
        for (auto s = scopes.rbegin(); s != scopes.rend(); ++s) {
            for (const auto& v : s->names) if (v.second == name) taken = true;
            if (s->function) break;
        }
        scopes.back().names[name] = taken ? Unique(name) : name;
    }

    // ----- expressions -----
    // As the reader joins them: a text somewhere in it.
    static bool IsJoinedText(const Node& n) {
        return IsText(n) || (n.kind == Kind::Call && n.text == "toString") || (n.kind == Kind::Binary && n.text == "+" && (IsJoinedText(*n.children[0]) || IsJoinedText(*n.children[1])));
    }

    std::string Values(const Node& n, size_t from) {
        std::string list;
        for (size_t i = from; i < n.children.size(); ++i) list += (i > from ? ", " : "") + Value(*n.children[i]);
        return list;
    }

    bool IsYesOrNo(const Node& n) const {
        return n.kind == Kind::Member && known.TypeOf(n).type == Type::Boolean && MemberText(n.text)[0] != '|' && known.TypeOf(*n.children[0]).type == Type::Object;
    }
    std::string Subject(const Node& object) { return IsTold(object) ? "it" : Value(object, kJoin); }

    // `whole`: nothing stands behind it, so that a sentence may be its end.
    std::string Value(const Node& n, int least = kOr, bool whole = false) {
        int own = kReference;
        std::string e;
        switch (n.kind) {
            case Kind::Literal: e = LiteralText(n); if (IsNegative(n)) own = kSign; break;
            case Kind::Name: e = NameText(n.text); break;
            case Kind::ListOf: e = "{" + Values(n, 0) + "}"; break;
            case Kind::Unary: {
                if (n.text == "!") {
                    const Node& inner = *n.children[0];
                    own = kNot;
                    if (IsYesOrNo(inner)) { own = kCompare; e = Subject(*inner.children[0]) + " is not " + MemberText(inner.text); }
                    else e = "not " + Condition(inner, kNot);
                    break;
                }
                own = kSign;
                const std::string inner = Value(*n.children[0], kSign);
                e = n.text + (inner[0] == '-' ? "(" + inner + ")" : inner);
                break;
            }
            case Kind::Logical:
                own = n.text == "||" ? kOr : kAnd;
                e = Condition(*n.children[0], own) + (own == kOr ? " or " : " and ") + Condition(*n.children[1], own + 1);
                break;
            case Kind::Binary: e = BinaryOf(n, own); break;
            case Kind::Choice: e = "(if " + Condition(*n.children[0]) + " then " + Value(*n.children[1]) + " else " + Value(*n.children[2]) + ")"; break;
            case Kind::Member: e = MemberText(n.text) + Of(*n.children[0]); break;
            case Kind::Index: e = IndexOf(n); break;
            case Kind::Call: e = CallOf(n, own); break;
            case Kind::MemberCall: e = MemberCallOf(n, own, whole); break;
            case Kind::Assign: Refuse(n, "Setting a value inside an expression has no words in " + Syntax() + ": make it a statement of its own");
            case Kind::Step: Refuse(n, n.text + " inside an expression has no words in " + Syntax() + ": make it a statement of its own");
            default: Refuse(n, "This cannot be written in " + Syntax());
        }
        return own < least ? "(" + e + ")" : e;
    }

    std::string Syntax() const { return classic ? "Classic" : "Natural"; }

    // Where yes or no is asked: "sun is visible" for sun.visible.
    std::string Condition(const Node& n, int least = kOr) {
        if (!IsYesOrNo(n)) return Value(n, least);
        const std::string e = Subject(*n.children[0]) + " is " + MemberText(n.text);
        return kCompare < least ? "(" + e + ")" : e;
    }

    std::string BinaryOf(const Node& n, int& own) {
        const Node& a = *n.children[0];
        const Node& b = *n.children[1];
        const std::string& s = n.text;
        if (s == "+" && (IsJoinedText(a) || IsJoinedText(b))) { own = kJoin; return Value(a, kJoin) + " & " + Value(b, kSum); }
        if (s == "+" || s == "-") { own = kSum; return Value(a, kSum) + " " + s + " " + Value(b, kProduct); }
        if (s == "*" || s == "/" || s == "%") { own = kProduct; return Value(a, kProduct) + " " + (s == "%" ? "mod" : s) + " " + Value(b, kSign); }
        own = kCompare;
        const bool simple = b.kind == Kind::Literal || b.kind == Kind::Unary || b.kind == Kind::ListOf;
        const std::string sign = s == "==" ? (simple ? "is" : "is equal to") : s == "!=" ? (simple ? "is not" : "is not equal to") : s;
        return Value(a, kJoin) + " " + sign + " " + Value(b, kJoin);
    }

    // Items count from 1 in a sentence.
    std::string IndexOf(const Node& n) {
        const Node& i = *n.children[1];
        std::string number;
        if (IsWhole(i) && i.value.Integer() >= 0) number = std::to_string(i.value.Integer() + 1);
        else if (i.kind == Kind::Binary && i.text == "-" && IsWhole(*i.children[1]) && i.children[1]->value.Integer() == 1) {
            number = Value(*i.children[0]);
            if (i.children[0]->kind != Kind::Name || number.find(' ') != std::string::npos) number = "(" + number + ")";
        } else number = "(" + Value(i, kSum) + " + 1)";
        return "item " + number + " of " + (IsTold(*n.children[0]) ? "it" : Value(*n.children[0], kReference));
    }

    std::string Function(const std::string& name) const { return (IsTheirs(name) ? "my " : "") + (IsEnglishReserved(name) && name != "contains" ? "|" + name + "|" : name); }

    // contains, starts with: said between the two.
    static const char* Between(const std::string& name) {
        return name == "contains" ? " contains " : name == "startsWith" ? " starts with " : name == "endsWith" ? " ends with " : nullptr;
    }

    std::string CallOf(const Node& n, int& own) {
        const auto& v = n.children;
        const bool library = !functions.count(n.text);
        if (library && v.size() == 2 && Between(n.text)) { own = kCompare; return Value(*v[0], kJoin) + Between(n.text) + Value(*v[1], kJoin); }
        if (library && n.text == "count" && v.size() == 1 && v[0]->kind == Kind::Member) return "number of " + Value(*v[0], kReference);
        if (library && (n.text == "first" || n.text == "last") && v.size() == 1) return n.text + " item of " + (IsTold(*v[0]) ? "it" : Value(*v[0], kReference));
        // mm(10): 10 mm
        if (library && v.size() == 1 && IsNumber(*v[0]) && !IsNegative(*v[0]) && !IsEnglishReserved(n.text) && IsUnit(n.text)) return LiteralText(*v[0]) + " " + n.text;
        // application("UltraPaint"): application "UltraPaint"
        if (library && v.size() == 1 && IsText(*v[0]) && !IsEnglishReserved(n.text) && !IsTheirs(n.text))
            if (const auto* f = known.names.FindFunction(n.text); f && f->result.type == Type::Object) return n.text + " " + LiteralText(*v[0]);
        return Function(n.text) + "(" + Values(n, 0) + ")";
    }
    // A function of the application's own that makes a number of a number.
    bool IsUnit(const std::string& name) const {
        const auto* f = known.names.FindFunction(name);
        return f && f - known.names.Functions().data() >= static_cast<std::ptrdiff_t>(known.names.LibrarySize()) && f->parameters.size() == 1 &&
               (f->result.type == Type::Real || f->result.type == Type::Number);
    }

    const UltraScriptCommand* CommandOf(const Node& n) const {
        const TypeRef t = known.TypeOf(*n.children[0]);
        if (const auto* c = known.CommandOf(t, n.text)) return c;
        return Knowledge::IsUnknown(t) ? known.AnyCommand(n.text) : nullptr;
    }

    static bool IsPreposition(const std::string& word) {
        static const std::set<std::string> words = { "to", "by", "at", "with", "from", "about", "around", "into", "onto", "using", "through", "for" };
        return words.count(word) > 0;
    }

    // " by 45 about point(1, 2)": a value whose name is such a word gets it.
    std::string Said(const Node& n, const UltraScriptCommand* command, const std::string& word, size_t from = 1) {
        std::string text;
        for (size_t i = from; i < n.children.size(); ++i) {
            const bool named = i > from && command && i <= command->parameters.size() && IsPreposition(command->parameters[i - 1].name);
            text += i == from ? " " + word + " " : named ? " " + command->parameters[i - 1].name + " " : ", ";
            text += Value(*n.children[i]);
        }
        return text;
    }

    std::string MemberCallOf(const Node& n, int& own, bool whole) {
        const Node& object = *n.children[0];
        const auto* command = CommandOf(n);
        const size_t values = n.children.size() - 1;
        if (!command && values == 1 && Between(n.text)) { own = kCompare; return Value(object, kJoin) + Between(n.text) + Value(*n.children[1], kJoin); }
        if (command && command->makes && !IsEnglishReserved(n.text)) {
            if (!whole) own = kOr - 1;
            std::string what = "make " + MemberText(n.text);
            size_t from = 1;
            if (values && (command->parameters.front().type.type == Type::String || command->word.empty())) {      // text "Hello" at 10, 20
                const Node& first = *n.children[from++];
                const std::string text = Value(first);
                what += " " + (IsText(first) || (IsNumber(first) && !IsNegative(first)) ? text : "(" + text + ")");
            }
            return what + (n.children.size() > from ? Said(n, command, command->word.empty() ? "with" : command->word, from) : std::string()) +
                   (IsTold(object) ? std::string() : " in " + Value(object, kReference));
        }
        if (values == 1 && command && command->word.empty() && !IsEnglishReserved(n.text) && (IsText(*n.children[1]) || (IsNumber(*n.children[1]) && !IsNegative(*n.children[1]))))
            return MemberText(n.text) + " " + LiteralText(*n.children[1]) + Of(object);
        return (IsEnglishReserved(n.text) && n.text != "contains" ? "|" + n.text + "|" : n.text) + "(" + Values(n, 1) + ")" + Of(object);
    }

    // ----- sentences -----
    std::string Sentence(const Node& n) {
        const Node& object = *n.children[0];
        const auto* command = CommandOf(n);
        const size_t values = n.children.size() - 1;
        if (!command && n.text == "append" && values == 1) return "append " + Value(*n.children[1]) + " to " + Value(object, kReference);
        int own = kReference;
        if (command && command->makes) return MemberCallOf(n, own, true);
        const std::string whole = MemberCallOf(n, own, true);
        if (!command || IsText(object)) return own < kReference || (n.children.size() == 2 && whole.find('(') == std::string::npos) ? "get " + whole : whole;
        const std::string what = IsTold(object) ? std::string() : " " + Value(object, kReference);
        auto words = SplitWords(n.text);
        const auto plain = [](const std::string& w) { return !IsEnglishReserved(w) && !w.empty() && w[0] >= 'a' && w[0] <= 'z' && w != "get" && w != "make" && w != "copy" && w != "append" && w != "number" && w != "every"; };
        if (words.size() == 1 && plain(n.text)) {
            if (values == 0) return n.text + what;
            const Node& first = *n.children[1];
            if (command->word.empty()) return values == 1 && (IsText(first) || IsNumber(first)) && !IsNegative(first) ? n.text + " " + LiteralText(first) + Of(object) : n.text + "(" + Values(n, 1) + ")" + Of(object);
            return n.text + what + Said(n, command, command->word);
        }
        if (values == 0 && words.size() == 2 && words[0] == "to" && plain(words[1])) return (words[1] == "back" ? "send" : "bring") + what + " to " + words[1];     // toFront
        if (words.size() > 2 && plain(words[0]) && IsPreposition(words[1])) {
            if (values == 0 && words.size() == 3 && plain(words[2])) return words[0] + what + " " + words[1] + " " + words[2];                                          // convertToPath
            const TypeRef& first = command->parameters.empty() ? TypeRef() : command->parameters.front().type;
            if (values == 1 && first.type == Type::Object && JoinWords({ words[0], words[1], first.className }) == n.text && known.TypeOf(*n.children[1]).type == Type::Object)
                return words[0] + what + " " + words[1] + " " + Value(*n.children[1]);                                                                                 // moveToLayer
        }
        if (words.size() == 2 && plain(words[0])) {
            if (values > 0 && IsPreposition(words[1])) return words[0] + what + Said(n, command, words[1]);        // moveTo
            if (values == 0 && plain(words[1])) return words[0] + " " + words[1] + Of(object);                         // clearSelection
        }
        return n.text + "(" + Values(n, 1) + ")" + Of(object);
    }

    // ----- statements -----
    void Head(const std::string& line, const Node& n) { Line(line); Behind(n.line); }

    void Body(const Node& body, const std::string& end) {
        Open();
        scopes.emplace_back();
        if (body.kind == Kind::Block) { Statements(body); Before(body.endLine, false); }
        else Statement(body);
        scopes.pop_back();
        Close();
        if (!end.empty()) Line(end);
    }

    void Statements(const Node& block) override {
        std::vector<const Node*> all;
        for (const auto& s : block.children) if (s) all.push_back(s.get());
        Run(all, 0, all.size());
    }

    void Run(const std::vector<const Node*>& all, size_t from, size_t to) {
        if (!classic) { for (size_t i = from; i < to; ++i) Statement(*all[i]); return; }
        while (from < to) {
            if (all[from]->kind == Kind::Function) { Statement(*all[from++]); continue; }
            size_t end = from;
            while (end < to && all[end]->kind != Kind::Function) ++end;
            Tells(all, from, end);
            from = end;
        }
    }

    // How often a part of the script speaks to the name.
    static size_t Speaks(const Node& n, const std::string& name) {
        size_t times = 0;
        Visit(n, [&](const Node& c) { if ((c.kind == Kind::Member || c.kind == Kind::MemberCall) && c.children[0]->kind == Kind::Name && c.children[0]->text == name) ++times; });
        return times;
    }

    bool IsOpen(const std::string& name) const { return std::any_of(told.begin(), told.end(), [&](const Told& t) { return t.name == name; }); }

    // One tell around everything that speaks to an object of the
    // application, and one around each run of lines about one variable.
    void Tells(const std::vector<const Node*>& all, size_t from, size_t to) {
        std::string most;
        size_t times = 1;
        for (const auto& g : known.names.Globals()) {
            if (!g.value.IsObject() || IsOpen(g.name) || known.IsVariable(g.name)) continue;
            size_t n = 0;
            for (size_t i = from; i < to; ++i) n += Speaks(*all[i], g.name);
            if (n > times) { times = n; most = g.name; }
        }
        if (!most.empty()) {
            size_t first = from, last = to;
            while (!Speaks(*all[first], most)) ++first;
            while (!Speaks(*all[last - 1], most)) --last;
            Runs(all, from, first);
            InTell(most, *all[first], [&]() { Runs(all, first, last); });
            Runs(all, last, to);
        } else Runs(all, from, to);
    }

    template <class F> void InTell(const std::string& name, const Node& where, const F& write) {
        Before(where.line);
        Line("tell " + NameText(name));
        Node object;
        object.kind = Kind::Name;
        object.text = name;
        told.push_back({ name, known.TypeOf(object) });
        Open();
        write();
        Close();
        told.pop_back();
        Line("end tell");
    }

    // The variable a statement is about: sun.fill = "red", sun.move(1, 2).
    static std::string About(const Node& n) {
        const Node* object = n.kind == Kind::Assign && n.children[0]->kind == Kind::Member ? n.children[0]->children[0].get() : n.kind == Kind::MemberCall ? n.children[0].get() : nullptr;
        return object && object->kind == Kind::Name ? object->text : std::string();
    }

    void Runs(const std::vector<const Node*>& all, size_t from, size_t to) {
        while (from < to) {
            const std::string name = About(*all[from]);
            size_t end = from + 1;
            const bool object = !name.empty() && !IsOpen(name) && (known.TypeOf(*NameNode(name)).type == Type::Object);
            while (object && end < to && About(*all[end]) == name) ++end;
            if (end - from < 2) { Statement(*all[from++]); continue; }
            InTell(name, *all[from], [&]() { for (size_t i = from; i < end; ++i) Statement(*all[i]); });
            from = end;
        }
    }
    static NodePtr NameNode(const std::string& name) { return New(Kind::Name, Node(), name); }

    void Statement(const Node& n) {
        Before(n.line);
        switch (n.kind) {
            case Kind::Block:                                            // its own variables are renamed
                scopes.emplace_back();
                Statements(n);
                Before(n.endLine, false);
                scopes.pop_back();
                break;
            case Kind::Several: for (const auto& d : n.children) Statement(*d); break;
            case Kind::Declare: {
                const std::string value = n.children[0] ? Value(*n.children[0], kOr, true) : "null";
                Declare(n.text);
                Head("set " + NameText(n.text) + " to " + value, n);
                break;
            }
            case Kind::Assign: Set(n); break;
            case Kind::Step: {
                Node one;
                one.kind = Kind::Literal;
                one.value = UltraScriptValue(1);
                Change(n, *n.children[0], n.text.substr(0, 1), one);
                break;
            }
            case Kind::If: IfOf(n); break;
            case Kind::While: WhileOf(n); break;
            case Kind::For: ForOf(n); break;
            case Kind::ForEach: ForEachOf(n); break;
            case Kind::Break: Head("exit repeat", n); break;
            case Kind::Continue:
                if (!steps.empty() && steps.back()) Statement(*steps.back());
                Head("next repeat", n);
                break;
            case Kind::Return: Head(n.children[0] ? "return " + Value(*n.children[0], kOr, true) : "return", n); break;
            case Kind::Function: FunctionOf(n); break;
            case Kind::MemberCall: Head(Sentence(n), n); break;
            case Kind::Call: {
                const bool log = n.text == "log" && n.children.size() == 1 && !functions.count("log") && !IsTheirs("log");
                int own = kReference;
                const std::string e = CallOf(n, own);
                Head(log ? "log " + Value(*n.children[0], kOr, true) : n.text == "append" && n.children.size() == 2 && !functions.count("append")
                         ? "append " + Value(*n.children[1]) + " to " + Value(*n.children[0], kReference) : own < kReference || e.back() != ')' ? "get " + e : e, n);
                break;
            }
            default: Head("get " + Value(n, kOr, true), n); break;
        }
        Gap(n.endLine);
    }

    void Set(const Node& n) {
        const Node& target = *n.children[0];
        if (n.text != "=") { Change(n, target, n.text.substr(0, 1), *n.children[1]); return; }
        Head("set " + Value(target, kReference) + " to " + Value(*n.children[1], kOr, true), n);
    }

    // x += 1. What a command answers is asked for once.
    void Change(const Node& n, const Node& target, const std::string& sign, const Node& by) {
        auto place = CopyOf(target);
        bool asks = false;
        if (target.kind != Kind::Name) Visit(target, [&](const Node& c) { if (c.kind == Kind::MemberCall || c.kind == Kind::Call) asks = true; });
        if (asks) {
            const std::string name = Unique("target");
            Line("set " + name + " to " + Value(*target.children[0], kOr, true));
            known.Learn(name, known.TypeOf(*target.children[0]));
            place->children[0] = NameNode(name);
        }
        auto sum = New(Kind::Binary, n, sign);
        Add(sum, CopyOf(*place));
        Add(sum, CopyOf(by));
        Head("set " + Value(*place, kReference) + " to " + Value(*sum), n);
    }

    void IfOf(const Node& n) {
        Head("if " + Condition(*n.children[0]) + " then", n);
        for (const Node* at = &n; ; at = at->children[2].get()) {
            const Node* other = at->children[2].get();
            Body(*at->children[1], !other ? "end if" : other->kind != Kind::If ? "else" : "else if " + Condition(*other->children[0]) + " then");
            if (!other) return;
            if (other->kind != Kind::If) { Body(*other, "end if"); return; }
        }
    }

    void Loop(const Node& body, const Node* step) {
        steps.push_back(step);
        Body(body, step ? "" : "end repeat");
        steps.pop_back();
        if (!step) return;
        Open();
        Statement(*step);
        Close();
        Line("end repeat");
    }

    void WhileOf(const Node& n) {
        const Node& c = *n.children[0];
        const bool forever = c.kind == Kind::Literal && c.value.IsTrue();
        const bool until = c.kind == Kind::Unary && c.text == "!";
        Head(forever ? "repeat" : until ? "repeat until " + Condition(*c.children[0]) : "repeat while " + Condition(c), n);
        Loop(*n.children[1], nullptr);
    }

    // The whole number a value is, when the script says so.
    static bool Whole(const Node* n, int64_t& out) {
        if (!n) { out = 1; return true; }
        const bool minus = n->kind == Kind::Unary && n->text == "-";
        const Node& v = minus ? *n->children[0] : *n;
        if (!IsWhole(v)) return false;
        out = minus ? -v.value.Integer() : v.value.Integer();
        return true;
    }

    // from 1 to 10 by 2 - up to and with `to`, or up to it.
    std::string Numbers(const Node* from, const Node& to, const Node* by, bool withTheLast) {
        const std::string start = from ? Value(*from) : "0", step = by ? " by " + Value(*by) : std::string();
        if (withTheLast) return " from " + start + " to " + Value(to) + step;
        int64_t a = 0, b = 0, s = 1;
        if ((!from || Whole(from, a)) && Whole(&to, b) && Whole(by, s) && s != 0 && (b - a) / s >= 0 && b != a) {
            const int64_t last = a + ((b - a) + (s > 0 ? -1 : 1)) / s * s;
            return " from " + start + " to " + std::to_string(last) + step;
        }
        const bool length = to.kind == Kind::Member && (to.text == "length" || to.text == "count");
        if ((!from || Whole(from, a)) && !by && length) return " from " + start + " to " + Value(to, kSum) + " - 1";
        return " in range(" + start + ", " + Value(to) + (by ? ", " + Value(*by) : std::string()) + ")";
    }

    void ForEachOf(const Node& n) {
        const Node& list = *n.children[0];
        const auto part = [&list](size_t i) { return i < list.children.size() ? list.children[i].get() : nullptr; };
        const bool range = list.kind == Kind::Call && !functions.count(list.text) && !list.children.empty();
        std::string head;
        if (range && list.text == "range" && n.text == "_" && !part(1)) head = Value(*part(0), kSum) + " times";
        else if (range && list.text == "rangeTo" && part(1)) head = Numbers(part(0), *part(1), part(2), true);
        else if (range && list.text == "range") head = part(1) ? Numbers(part(0), *part(1), part(2), false) : Numbers(nullptr, *part(0), nullptr, false);
        else head = " in " + Value(list, kOr, true);
        scopes.emplace_back();
        scopes.back().names[n.text] = n.text == "_" ? "one" : n.text;
        const bool times = head[0] != ' ';
        Head("repeat " + (times ? head : "with " + Bare(scopes.back().names[n.text]) + head), n);
        Loop(*n.children[1], nullptr);
        scopes.pop_back();
    }

    // Whether a bound stays as it is while the loop runs.
    bool IsSteady(const Node& bound, const Node& body) const {
        bool steady = true, length = false;
        Visit(bound, [&](const Node& n) {
            if (n.kind == Kind::Name) steady = steady && !Sets(body, n.text);
            else if (n.kind == Kind::Member) { if (n.text == "length" || n.text == "count") length = true; else steady = false; }
            else if (n.kind != Kind::Literal && n.kind != Kind::Unary && n.kind != Kind::Binary) steady = false;
        });
        if (steady) Visit(body, [&](const Node& n) {
            if (n.kind != Kind::Call && n.kind != Kind::MemberCall) return;
            if (functions.count(n.text) || (length && (n.text == "append" || n.text == "insert" || n.text == "removeItem"))) steady = false;
        });
        return steady;
    }

    // for (let i = a; i < b; i += c): counted, when that is what it does.
    bool Counts(const Node& n) {
        const Node* start = n.children[0].get();
        const Node* condition = n.children[1].get();
        const Node* step = n.children[2].get();
        const Node& body = *n.children[3];
        if (!start || start->kind != Kind::Declare || !start->children[0] || !condition || condition->kind != Kind::Binary || !step) return false;
        const std::string& i = start->text;
        const std::string& sign = condition->text;
        const auto isIt = [&i](const Node& e) { return e.kind == Kind::Name && e.text == i; };
        if (!isIt(*condition->children[0]) || (sign[0] != '<' && sign[0] != '>') || !isIt(*step->children[0]) || Sets(body, i)) return false;
        const Node& bound = *condition->children[1];
        if (!IsSteady(bound, body)) return false;
        bool down = false;
        NodePtr by;
        if (step->kind == Kind::Step) down = step->text == "--";
        else if (step->kind == Kind::Assign && (step->text == "+=" || step->text == "-=") && IsNumber(*step->children[1])) {
            down = step->text == "-=";
            by = CopyOf(*step->children[1]);
            if (by->value.Number() <= 0) return false;
            int64_t whole = 0;
            if (!Whole(by.get(), whole)) { if (sign.size() < 2) return false; }        // 0.1 at a time, up to and with
            else if (whole == 1) by = nullptr;
        } else return false;
        if (down != (sign[0] == '>')) return false;
        if (down) {
            auto minus = New(Kind::Unary, n, "-");
            if (!by) { by = New(Kind::Literal, n, "1"); by->value = UltraScriptValue(1); }
            Add(minus, std::move(by));
            by = std::move(minus);
        }
        const std::string head = Numbers(start->children[0].get(), bound, by.get(), sign.size() == 2);
        scopes.emplace_back();
        scopes.back().names[i] = i;
        Head("repeat with " + Bare(i) + head, n);
        Loop(body, nullptr);
        scopes.pop_back();
        return true;
    }

    void ForOf(const Node& n) {
        if (Counts(n)) return;
        scopes.emplace_back();
        if (n.children[0]) { if (n.children[0]->kind == Kind::Declare || n.children[0]->kind == Kind::Several || n.children[0]->kind == Kind::Assign) Statement(*n.children[0]); }
        Line(n.children[1] ? "repeat while " + Condition(*n.children[1]) : "repeat");
        Loop(*n.children[3], n.children[2].get());
        scopes.pop_back();
    }

    void FunctionOf(const Node& n) {
        std::string names;
        const std::vector<Told> outerTold = std::move(told);
        told.clear();
        scopes.emplace_back();
        scopes.back().function = true;
        for (const auto& p : n.names) { scopes.back().names[p] = p; names += (names.empty() ? "" : ", ") + Bare(p); }
        Head("on " + Bare(n.text) + "(" + names + ")", n);
        // Variables of the script it sets.
        std::set<std::string> own(n.names.begin(), n.names.end());
        std::vector<std::string> outer;
        Visit(*n.children[0], [&own](const Node& c) { if (c.kind == Kind::Declare || c.kind == Kind::ForEach) own.insert(c.text); });
        Visit(*n.children[0], [&](const Node& c) {
            if ((c.kind == Kind::Assign || c.kind == Kind::Step) && c.children[0]->kind == Kind::Name && own.insert(c.children[0]->text).second) outer.push_back(c.children[0]->text);
        });
        if (!outer.empty()) {
            std::string list;
            for (const auto& v : outer) list += (list.empty() ? "" : ", ") + Bare(v);
            Open();
            Line("global " + list);
            Close();
        }
        Body(*n.children[0], "end " + Bare(n.text));
        scopes.pop_back();
        told = outerTold;
    }

    bool classic = false;
    std::vector<Told> told;
    std::vector<Scope> scopes;
    std::vector<const Node*> steps;          // of the loops around: what goes in front of the next round
};

} // namespace

UltraScriptWritten UltraScriptWriter::Write(const UltraScriptProgram& program, UltraScriptSyntax syntax, const UltraScriptEnvironment& names) {
    UltraScriptWritten written;
    if (!program.success || !program.body) {
        written.errorMessage = program.errorMessage;
        written.errorLine = program.errorLine;
        return written;
    }
    // Internal to this file: how deep in an expression a refusal is found.
    try {
        const NodePtr body = program.syntax == UltraScriptSyntax::Modern ? CopyOf(*program.body) : Settler(names).Program(*program.body);
        if (syntax == UltraScriptSyntax::Modern) written.text = ModernPage(program, "//", names).Write(*body);
        else written.text = SentencePage(program, names, syntax == UltraScriptSyntax::Classic).Write(*body);
        written.success = true;
    } catch (const Refusal& r) {
        written.errorMessage = r.message;
        written.errorLine = r.line;
    }
    return written;
}

UltraScriptWritten UltraScriptWriter::Translate(const std::string& script, UltraScriptSyntax from, UltraScriptSyntax to, const UltraScriptEnvironment& names) {
    if (from == to) {
        UltraScriptWritten same;
        same.success = true;
        same.text = script;
        return same;
    }
    return Write(UltraScriptParser::Parse(script, from), to, names);
}

} // namespace UltraCanvas

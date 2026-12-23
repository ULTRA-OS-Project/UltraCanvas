// core/UltraScript/UltraScriptExchange.cpp
// Objects of one program in the hands of a script that runs in another.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptExchange.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace UltraCanvas {

namespace {

using Value = UltraScriptValue;
using Type = UltraScriptType;

constexpr int kDeepest = 64;                                 // lists inside lists

const std::vector<Type>& AllTypes() {
    static const std::vector<Type> types = { Type::Void, Type::String, Type::Integer, Type::Real, Type::Boolean, Type::Color,
                                             Type::Point, Type::Rect, Type::Object, Type::List, Type::Any, Type::Number };
    return types;
}

JSONValue TypeToJson(const UltraScriptTypeRef& type) {
    JSONValue j = JSONValue::MakeObject();
    j.Set("type", UltraScriptTypeName(type.type));
    if (!type.className.empty()) j.Set("class", type.className);
    if (type.orNull) j.Set("null", true);
    return j;
}

UltraScriptTypeRef TypeFromJson(const JSONValue& json, const void* origin) {
    UltraScriptTypeRef type;
    const std::string name = json.Get("type").GetString();
    for (const Type t : AllTypes()) if (name == UltraScriptTypeName(t)) type.type = t;
    type.className = json.Get("class").GetString();
    type.orNull = json.Get("null").GetBoolean();
    type.origin = origin;
    return type;
}

JSONValue ClassToJson(const UltraScriptClass& c) {
    JSONValue properties = JSONValue::MakeArray();
    for (const auto& p : c.Properties()) {
        JSONValue j = JSONValue::MakeObject();
        j.Set("name", p.name);
        j.Set("type", TypeToJson(p.type));
        j.Set("description", p.description);
        if (p.set) j.Set("settable", true);
        properties.Append(std::move(j));
    }
    JSONValue commands = JSONValue::MakeArray();
    for (const auto& command : c.Commands()) {
        JSONValue parameters = JSONValue::MakeArray();
        for (const auto& p : command.parameters) {
            JSONValue j = JSONValue::MakeObject();
            j.Set("name", p.name);
            j.Set("type", TypeToJson(p.type));
            j.Set("description", p.description);
            if (p.optional) j.Set("optional", true);
            parameters.Append(std::move(j));
        }
        JSONValue j = JSONValue::MakeObject();
        j.Set("name", command.name);
        j.Set("description", command.description);
        j.Set("parameters", std::move(parameters));
        j.Set("result", TypeToJson(command.result));
        if (!command.word.empty()) j.Set("word", command.word);
        if (command.makes) j.Set("makes", true);
        commands.Append(std::move(j));
    }
    JSONValue j = JSONValue::MakeObject();
    j.Set("name", c.Name());
    j.Set("description", c.Description());
    j.Set("properties", std::move(properties));
    j.Set("commands", std::move(commands));
    return j;
}

// Everything but lists and objects. A text, a truth and a number are
// themselves; the rest is an object that says what it is.
JSONValue PlainToJson(const Value& value) {
    JSONValue j = JSONValue::MakeObject();
    switch (value.Type()) {
        case Type::String: return JSONValue(value.Text());
        case Type::Integer: return JSONValue(value.Integer());
        case Type::Boolean: return JSONValue(value.Boolean());
        case Type::Real:
            if (std::isfinite(value.Number())) return JSONValue(value.Number());
            j.Set("real", std::isnan(value.Number()) ? "nan" : value.Number() > 0 ? "inf" : "-inf");
            return j;
        case Type::Color: j.Set("color", JSON::FromColor(value.ColorValue())); return j;
        case Type::Point: {
            const Point2Dd p = value.PointValue();
            JSONValue list = JSONValue::MakeArray();
            list.Append(p.x).Append(p.y);
            j.Set("point", std::move(list));
            return j;
        }
        case Type::Rect: {
            const Rect2Dd r = value.RectValue();
            JSONValue list = JSONValue::MakeArray();
            list.Append(r.x).Append(r.y).Append(r.width).Append(r.height);
            j.Set("rect", std::move(list));
            return j;
        }
        default: return JSONValue();
    }
}

bool PlainFromJson(const JSONValue& json, Value& out) {
    if (json.IsNull()) { out = Value(); return true; }
    if (json.IsBoolean()) { out = Value(json.GetBoolean()); return true; }
    if (json.IsInteger()) { out = Value(json.GetInteger()); return true; }
    if (json.IsNumber()) { out = Value(json.GetNumber()); return true; }
    if (json.IsString()) { out = Value(json.GetString()); return true; }
    if (!json.IsObject()) return false;
    const auto numbers = [](const JSONValue& list, size_t count) {
        if (!list.IsArray() || list.GetSize() != count) return false;
        for (const auto& n : list.GetElements()) if (!n.IsNumber()) return false;
        return true;
    };
    if (const JSONValue* real = json.Find("real")) {
        const std::string text = real->GetString();
        out = Value(text == "nan" ? std::nan("") : text == "-inf" ? -HUGE_VAL : HUGE_VAL);
        return true;
    }
    if (const JSONValue* color = json.Find("color")) {
        Color c;
        if (!JSON::ToColor(*color, c)) return false;
        out = Value(c);
        return true;
    }
    if (const JSONValue* p = json.Find("point"); p && numbers(*p, 2)) {
        out = Value(Point2Dd(p->At(0).GetNumber(), p->At(1).GetNumber()));
        return true;
    }
    if (const JSONValue* r = json.Find("rect"); r && numbers(*r, 4)) {
        out = Value(Rect2Dd(r->At(0).GetNumber(), r->At(1).GetNumber(), r->At(2).GetNumber(), r->At(3).GetNumber()));
        return true;
    }
    return false;
}

} // namespace

// ===========================================================================
// THE PROGRAM ITSELF
// ===========================================================================

UltraScriptProgramObject::UltraScriptProgramObject(std::string programName)
    : name(std::move(programName)), described("Program", "An application that runs: its windows, and what it lets scripts work with.") {}

void UltraScriptProgramObject::Add(UltraScriptProperty property) {
    if (!described.FindProperty(property.name)) described.OwnProperties().push_back(std::move(property));
}

void UltraScriptProgramObject::Add(UltraScriptCommand command) {
    if (!described.FindCommand(command.name)) described.OwnCommands().push_back(std::move(command));
}

void UltraScriptProgramObject::AddNames(const UltraScriptEnvironment& names) {
    if (const auto* app = names.FindGlobal("app"); app && app->value.IsObject()) {
        const auto object = app->value.ObjectValue();
        for (const auto& member : object->GetScriptClass().MemberNames())
            if (!described.FindProperty(member) && !described.FindCommand(member)) ofTheApplication.insert(member);
        for (UltraScriptProperty p : object->GetScriptClass().Properties()) {
            p.get = [object, get = p.get](IUltraScriptable&, UltraScriptCall& call) { return get(*object, call); };
            if (p.set) p.set = [object, set = p.set](IUltraScriptable&, const Value& v, UltraScriptCall& call) { set(*object, v, call); };
            Add(std::move(p));
        }
        for (UltraScriptCommand c : object->GetScriptClass().Commands()) {
            c.run = [object, run = c.run](IUltraScriptable&, UltraScriptCall& call) { return run(*object, call); };
            Add(std::move(c));
        }
    }
    for (const auto& global : names.Globals()) {
        UltraScriptProperty p;
        p.name = global.name;
        p.description = global.description;
        p.type = global.value.IsObject() ? UltraScriptTypeRef::Object(global.value.TypeName()) : UltraScriptTypeRef(global.value.Type());
        p.get = [value = global.value](IUltraScriptable&, UltraScriptCall&) { return value; };
        Add(std::move(p));
    }
    for (size_t i = names.LibrarySize(); i < names.Functions().size(); ++i) {
        const UltraScriptFunction& f = names.Functions()[i];
        UltraScriptCommand c;
        c.name = f.name;
        c.description = f.description;
        c.parameters = f.parameters;
        c.result = f.result;
        c.run = [run = f.run](IUltraScriptable&, UltraScriptCall& call) { return run(call); };
        Add(std::move(c));
    }
}

// ===========================================================================
// THE DRIVEN PROGRAM'S SIDE
// ===========================================================================

UltraScriptExporter::UltraScriptExporter(std::shared_ptr<IUltraScriptable> program) { objects.push_back(std::move(program)); }

size_t UltraScriptExporter::ObjectCount() const {
    return static_cast<size_t>(std::count_if(objects.begin() + 1, objects.end(), [](const auto& o) { return o != nullptr; }));
}

JSONValue UltraScriptExporter::Root() {
    JSONValue reply = JSONValue::MakeObject();
    const UltraScriptClass& c = objects.front()->GetScriptClass();
    described.insert(c.Name());
    JSONValue list = JSONValue::MakeArray();
    list.Append(ClassToJson(c));
    reply.Set("classes", std::move(list));
    JSONValue value = JSONValue::MakeObject();
    value.Set("object", int64_t{0});
    value.Set("class", c.Name());
    value.Set("name", objects.front()->GetScriptName());
    reply.Set("value", std::move(value));
    return reply;
}

JSONValue UltraScriptExporter::Encode(const Value& value, JSONValue& reply) {
    if (value.IsList()) {
        JSONValue list = JSONValue::MakeArray();
        for (const auto& item : value.ListValue()->items) list.Append(Encode(item, reply));
        return list;
    }
    if (!value.IsObject()) return PlainToJson(value);
    const auto object = value.ObjectValue();
    const UltraScriptClass& c = object->GetScriptClass();
    if (described.insert(c.Name()).second) {
        JSONValue list = reply.Get("classes");
        list.Append(ClassToJson(c));
        reply.Set("classes", std::move(list));
    }
    JSONValue j = JSONValue::MakeObject();
    j.Set("object", static_cast<int64_t>(objects.size()));
    j.Set("class", c.Name());
    j.Set("name", object->GetScriptName());
    objects.push_back(object);
    return j;
}

std::shared_ptr<IUltraScriptable> UltraScriptExporter::Find(const JSONValue& number) const {
    const int64_t i = number.IsInteger() ? number.GetInteger() : -1;
    return i >= 0 && i < static_cast<int64_t>(objects.size()) ? objects[static_cast<size_t>(i)] : nullptr;
}

bool UltraScriptExporter::Decode(const JSONValue& json, Value& out, std::string& error, int depth) const {
    if (json.IsArray() && depth < kDeepest) {
        std::vector<Value> items;
        for (const auto& item : json.GetElements()) {
            Value v;
            if (!Decode(item, v, error, depth + 1)) return false;
            items.push_back(std::move(v));
        }
        out = Value::List(std::move(items));
        return true;
    }
    if (const JSONValue* number = json.Find("object")) {
        const auto object = Find(*number);
        if (!object) { error = "There is no such object any more"; return false; }
        out = Value(object);
        return true;
    }
    if (PlainFromJson(json, out)) return true;
    error = "This value cannot be read";
    return false;
}

bool UltraScriptExporter::Answer(const std::string& verb, const JSONValue& arguments, JSONValue& reply, std::string& error) {
    reply = JSONValue::MakeObject();
    for (const auto& number : arguments.Get("release").GetElements()) {
        const int64_t i = number.GetInteger();
        if (i > 0 && i < static_cast<int64_t>(objects.size())) objects[static_cast<size_t>(i)] = nullptr;
    }
    const auto object = Find(arguments.Get("object"));
    if (!object) { error = "There is no such object any more"; return false; }
    if (onUse) {
        error = onUse(*object, arguments.Get(verb == "run" ? "command" : "property").GetString());
        if (!error.empty()) return false;
    }
    const UltraScriptClass& c = object->GetScriptClass();
    JSONValue lines = JSONValue::MakeArray();
    const auto log = [&lines](const std::string& line) { lines.Append(line); };
    UltraScriptCall call;
    Value answer;
    if (verb == "get" || verb == "set") {
        const std::string property = arguments.Get("property").GetString();
        const UltraScriptProperty* p = c.FindProperty(property);
        if (!p) { error = c.Name() + " has no " + property; return false; }
        call.log = log;
        if (verb == "get") {
            answer = p->get(*object, call);
        } else {
            Value given, converted;
            if (!p->set) { error = property + " of " + Value(object).ToText() + " can only be read"; return false; }
            if (!Decode(arguments.Get("value"), given, error)) return false;
            if (!p->type.Accept(given, converted)) { error = property + " must be " + p->type.Describe() + ", not " + UltraScriptDescribe(given); return false; }
            p->set(*object, converted, call);
        }
    } else if (verb == "run") {
        const std::string name = arguments.Get("command").GetString();
        const UltraScriptCommand* command = c.FindCommand(name);
        if (!command) { error = c.Name() + " has no " + name; return false; }
        std::vector<Value> values;
        for (const auto& item : arguments.Get("arguments").GetElements()) {
            Value v;
            if (!Decode(item, v, error)) return false;
            values.push_back(std::move(v));
        }
        if (!UltraScriptAcceptArguments(name, command->parameters, false, values, error)) return false;
        call = UltraScriptCall(std::move(values));
        call.log = log;
        answer = command->run(*object, call);
    } else if (verb == "same") {
        const auto other = Find(arguments.Get("other"));
        answer = Value(other && object->IsSameScriptObject(*other));
    } else {
        error = "There is nothing called " + verb;
        return false;
    }
    if (call.Failed()) { error = call.Message(); return false; }
    // Encode writes the classes into `reply` as it meets them.
    JSONValue value = Encode(answer, reply);
    reply.Set("value", std::move(value));
    if (lines.GetSize() > 0) reply.Set("log", std::move(lines));
    return true;
}

// ===========================================================================
// THE SCRIPT'S SIDE
// ===========================================================================

struct UltraScriptImporter::Class : UltraScriptClass {
    using UltraScriptClass::UltraScriptClass;
    std::vector<UltraScriptProperty>& OwnProperties() { return properties; }
    std::vector<UltraScriptCommand>& OwnCommands() { return commands; }
};

class UltraScriptImporter::Object : public IUltraScriptable {
public:
    Object(std::shared_ptr<UltraScriptImporter> importer, int64_t objectNumber, std::shared_ptr<const Class> of, std::string called)
        : from(std::move(importer)), number(objectNumber), c(std::move(of)), name(std::move(called)) {}
    ~Object() override { if (number > 0) from->released.push_back(number); }

    std::string GetScriptName() const override { return name; }
    const UltraScriptClass& GetScriptClass() const override { return *c; }
    const void* GetScriptOrigin() const override { return from.get(); }
    bool IsSameScriptObject(const IUltraScriptable& other) const override {
        if (other.GetScriptOrigin() != from.get()) return false;
        const auto& o = static_cast<const Object&>(other);
        if (o.number == number) return true;
        if (o.c != c) return false;
        JSONValue arguments = JSONValue::MakeObject();
        arguments.Set("object", number).Set("other", o.number);
        Value same;
        UltraScriptCall call;
        return from->Request("same", std::move(arguments), same, call) && same.Boolean();
    }

    const std::shared_ptr<UltraScriptImporter> from;
    const int64_t number;
    const std::shared_ptr<const Class> c;
    std::string name;
};

std::shared_ptr<UltraScriptImporter> UltraScriptImporter::Open(std::string application, const JSONValue& root, Ask ask) {
    auto importer = std::make_shared<UltraScriptImporter>();
    importer->application = std::move(application);
    importer->ask = std::move(ask);
    importer->Learn(root.Get("classes"));
    importer->root = root.Get("value");
    return importer->Program().IsObject() ? importer : nullptr;
}

UltraScriptValue UltraScriptImporter::Program() {
    Value program;
    return Decode(root, program) ? program : Value();
}

void UltraScriptImporter::Learn(const JSONValue& list) {
    for (const auto& json : list.GetElements()) {
        const std::string name = json.Get("name").GetString();
        if (name.empty() || classes.count(name)) continue;
        auto c = std::make_shared<Class>(name, json.Get("description").GetString());
        for (const auto& p : json.Get("properties").GetElements()) {
            UltraScriptProperty property;
            property.name = p.Get("name").GetString();
            property.type = TypeFromJson(p.Get("type"), this);
            property.description = p.Get("description").GetString();
            property.get = [propertyName = property.name](IUltraScriptable& o, UltraScriptCall& call) {
                auto& object = static_cast<Object&>(o);
                JSONValue arguments = JSONValue::MakeObject();
                arguments.Set("object", object.number).Set("property", propertyName);
                Value answer;
                object.from->Request("get", std::move(arguments), answer, call);
                return answer;
            };
            if (p.Get("settable").GetBoolean())
                property.set = [propertyName = property.name](IUltraScriptable& o, const Value& value, UltraScriptCall& call) {
                    auto& object = static_cast<Object&>(o);
                    JSONValue json, arguments = JSONValue::MakeObject();
                    std::string error;
                    if (!object.from->Encode(value, json, error)) { call.Fail(error); return; }
                    arguments.Set("object", object.number).Set("property", propertyName).Set("value", std::move(json));
                    Value answer;
                    if (object.from->Request("set", std::move(arguments), answer, call) && propertyName == "name" && value.IsString()) object.name = value.Text();
                };
            c->OwnProperties().push_back(std::move(property));
        }
        for (const auto& given : json.Get("commands").GetElements()) {
            UltraScriptCommand command;
            command.name = given.Get("name").GetString();
            command.description = given.Get("description").GetString();
            for (const auto& p : given.Get("parameters").GetElements())
                command.parameters.push_back({ p.Get("name").GetString(), TypeFromJson(p.Get("type"), this), p.Get("description").GetString(), p.Get("optional").GetBoolean() });
            command.result = TypeFromJson(given.Get("result"), this);
            command.word = given.Get("word").GetString();
            command.makes = given.Get("makes").GetBoolean();
            command.run = [commandName = command.name](IUltraScriptable& o, UltraScriptCall& call) {
                auto& object = static_cast<Object&>(o);
                JSONValue list = JSONValue::MakeArray();
                for (size_t i = 0; i < call.Count(); ++i) {
                    JSONValue json;
                    std::string error;
                    if (!object.from->Encode(call[i], json, error)) return call.Fail(error);
                    list.Append(std::move(json));
                }
                JSONValue arguments = JSONValue::MakeObject();
                arguments.Set("object", object.number).Set("command", commandName).Set("arguments", std::move(list));
                Value answer;
                object.from->Request("run", std::move(arguments), answer, call);
                return answer;
            };
            c->OwnCommands().push_back(std::move(command));
        }
        classes[name] = std::move(c);
    }
}

bool UltraScriptImporter::Request(const std::string& verb, JSONValue arguments, Value& answer, UltraScriptCall& call) {
    if (!ask) { call.Fail("The script that worked with " + application + " has ended"); return false; }
    if (!released.empty()) {
        JSONValue list = JSONValue::MakeArray();
        for (const int64_t number : released) list.Append(number);
        released.clear();
        arguments.Set("release", std::move(list));
    }
    JSONValue reply;
    std::string error;
    if (!ask(verb, arguments, reply, error)) { call.Fail(error); return false; }
    Learn(reply.Get("classes"));
    if (call.log) for (const auto& line : reply.Get("log").GetElements()) call.log(line.GetString());
    if (Decode(reply.Get("value"), answer)) return true;
    call.Fail(application + " gave an answer that cannot be read");
    return false;
}

bool UltraScriptImporter::Encode(const Value& value, JSONValue& out, std::string& error) const {
    if (value.IsList()) {
        out = JSONValue::MakeArray();
        for (const auto& item : value.ListValue()->items) {
            JSONValue json;
            if (!Encode(item, json, error)) return false;
            out.Append(std::move(json));
        }
        return true;
    }
    if (!value.IsObject()) { out = PlainToJson(value); return true; }
    const auto object = value.ObjectValue();
    if (object->GetScriptOrigin() != this) { error = value.ToText() + " does not belong to " + application + " and cannot be given to it"; return false; }
    out = JSONValue::MakeObject();
    out.Set("object", static_cast<const Object&>(*object).number);
    return true;
}

bool UltraScriptImporter::Decode(const JSONValue& json, Value& out, int depth) {
    if (json.IsArray() && depth < kDeepest) {
        std::vector<Value> items;
        for (const auto& item : json.GetElements()) {
            Value v;
            if (!Decode(item, v, depth + 1)) return false;
            items.push_back(std::move(v));
        }
        out = Value::List(std::move(items));
        return true;
    }
    if (const JSONValue* number = json.Find("object")) {
        const auto c = classes.find(json.Get("class").GetString());
        if (c == classes.end() || !number->IsInteger()) return false;
        out = Value(std::static_pointer_cast<IUltraScriptable>(std::make_shared<Object>(shared_from_this(), number->GetInteger(), c->second, json.Get("name").GetString())));
        return true;
    }
    return PlainFromJson(json, out);
}

} // namespace UltraCanvas

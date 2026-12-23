// include/UltraScript/UltraScriptObject.h
// How an application shows itself to UltraScript: objects with properties and
// commands, the names a script starts out with, and the dictionary that lists
// it all.
//
// A class of objects is described once, not per object:
//
//     static const UltraScriptClassOf<LampObject>& LampClass() {
//         static const auto lamp = [] {
//             UltraScriptClassOf<LampObject> c("Lamp", "A lamp of the room");
//             c.Property("on", UltraScriptType::Boolean, "Whether it is lit",
//                        [](LampObject& l, UltraScriptCall&) { return UltraScriptValue(l.lit); },
//                        [](LampObject& l, const UltraScriptValue& v, UltraScriptCall&) { l.lit = v.Boolean(); });
//             c.Command("blink", "Goes off and on", {{"times", UltraScriptType::Integer, "How often"}},
//                       UltraScriptType::Void,
//                       [](LampObject& l, UltraScriptCall& call) { l.Blink(call[0].Integer()); return UltraScriptValue(); });
//             return c;
//         }();
//         return lamp;
//     }
//
// The executor checks and converts every value by the declared types before a
// setter or a command sees it. What goes wrong is said with call.Fail(...);
// nothing throws.
// Version: 1.1.0 - objects of another program (GetScriptOrigin), UltraScriptAcceptArguments
// Version: 1.0.0 - classes, objects, functions, the environment and the dictionary
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraScript/UltraScriptParser.h"
#include "UltraScript/UltraScriptValue.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

class UltraScriptClass;

// ===== A CALL =====
// What a getter, a setter, a command or a function is handed.
class UltraScriptCall {
public:
    explicit UltraScriptCall(std::vector<UltraScriptValue> list = {}) : arguments(std::move(list)) {}

    // An argument, already of the declared type; null for an optional one
    // left out.
    const UltraScriptValue& operator[](size_t index) const;
    size_t Count() const { return arguments.size(); }
    bool Has(size_t index) const { return !(*this)[index].IsNull(); }

    // Ends the script with this message (English; it is shown with the line).
    // The value returned afterwards is dropped, so `return call.Fail(...)`.
    UltraScriptValue Fail(const std::string& message);
    bool Failed() const { return failed; }
    const std::string& Message() const { return message; }

    // A line for the script's output, as log() writes.
    std::function<void(const std::string&)> log;

private:
    std::vector<UltraScriptValue> arguments;
    std::string message;
    bool failed = false;
};

// ===== DECLARED TYPES =====
// A type as a property, a parameter or a result declares it: with the class
// for an object, or for the objects of a list; and whether null will do.
struct UltraScriptTypeRef {
    UltraScriptType type = UltraScriptType::Any;
    std::string className;
    bool orNull = false;
    // Of which program its objects are (IUltraScriptable::GetScriptOrigin): a
    // Shape of another program is no Shape to a command of this one.
    const void* origin = nullptr;

    UltraScriptTypeRef() = default;
    UltraScriptTypeRef(UltraScriptType t) : type(t) {}
    static UltraScriptTypeRef Object(std::string name) { UltraScriptTypeRef r(UltraScriptType::Object); r.className = std::move(name); return r; }
    static UltraScriptTypeRef ListOf(std::string name) { UltraScriptTypeRef r(UltraScriptType::List); r.className = std::move(name); return r; }
    UltraScriptTypeRef OrNull() const { UltraScriptTypeRef r = *this; r.orNull = true; return r; }

    std::string Describe() const;            // "Shape", "list of Shape", "color or null"
    // `value` as this type; on false `out` is untouched.
    bool Accept(const UltraScriptValue& value, UltraScriptValue& out) const;
};

struct UltraScriptParameter {
    std::string name;
    UltraScriptTypeRef type;
    std::string description;
    bool optional = false;                   // may be left out: null then
};

// ===== CLASSES =====
struct UltraScriptProperty {
    std::string name;
    UltraScriptTypeRef type;
    std::string description;
    std::function<UltraScriptValue(IUltraScriptable&, UltraScriptCall&)> get;
    std::function<void(IUltraScriptable&, const UltraScriptValue&, UltraScriptCall&)> set;   // empty: read only
};

struct UltraScriptCommand {
    std::string name;
    std::string description;
    std::vector<UltraScriptParameter> parameters;
    UltraScriptTypeRef result = UltraScriptType::Void;
    std::function<UltraScriptValue(IUltraScriptable&, UltraScriptCall&)> run;
    // How Natural and Classic scripts are written, not what they may say:
    // the word in front of the values (move sun "by" 10, 20), and whether the
    // name is what it makes (make circle at 100, 100, 50).
    std::string word;
    bool makes = false;
};

class UltraScriptClass {
public:
    UltraScriptClass(std::string className, std::string text) : name(std::move(className)), description(std::move(text)) {}
    const std::string& Name() const { return name; }
    const std::string& Description() const { return description; }
    const std::vector<UltraScriptProperty>& Properties() const { return properties; }
    const std::vector<UltraScriptCommand>& Commands() const { return commands; }
    const UltraScriptProperty* FindProperty(const std::string& propertyName) const;
    const UltraScriptCommand* FindCommand(const std::string& commandName) const;
    // Every name behind the dot, for a "did you mean".
    std::vector<std::string> MemberNames() const;

protected:
    std::string name, description;
    std::vector<UltraScriptProperty> properties;
    std::vector<UltraScriptCommand> commands;
};

// A class whose getters, setters and commands take the object as what it is.
template <class T>
class UltraScriptClassOf : public UltraScriptClass {
public:
    using UltraScriptClass::UltraScriptClass;

    UltraScriptClassOf& Property(std::string propertyName, UltraScriptTypeRef type, std::string text,
                                 std::function<UltraScriptValue(T&, UltraScriptCall&)> get,
                                 std::function<void(T&, const UltraScriptValue&, UltraScriptCall&)> set = nullptr) {
        UltraScriptProperty p;
        p.name = std::move(propertyName);
        p.type = std::move(type);
        p.description = std::move(text);
        p.get = [get = std::move(get)](IUltraScriptable& o, UltraScriptCall& call) { return get(static_cast<T&>(o), call); };
        if (set) p.set = [set = std::move(set)](IUltraScriptable& o, const UltraScriptValue& v, UltraScriptCall& call) { set(static_cast<T&>(o), v, call); };
        properties.push_back(std::move(p));
        return *this;
    }

    UltraScriptClassOf& Command(std::string commandName, std::string text, std::vector<UltraScriptParameter> parameters,
                                UltraScriptTypeRef result, std::function<UltraScriptValue(T&, UltraScriptCall&)> run) {
        UltraScriptCommand c;
        c.name = std::move(commandName);
        c.description = std::move(text);
        c.parameters = std::move(parameters);
        c.result = std::move(result);
        c.run = [run = std::move(run)](IUltraScriptable& o, UltraScriptCall& call) { return run(static_cast<T&>(o), call); };
        commands.push_back(std::move(c));
        return *this;
    }

    // Of the command just added: see UltraScriptCommand.
    UltraScriptClassOf& Spoken(std::string word) { commands.back().word = std::move(word); return *this; }
    UltraScriptClassOf& Making(std::string word) { commands.back().makes = true; return Spoken(std::move(word)); }
};

// ===== OBJECTS =====
class IUltraScriptable {
public:
    virtual ~IUltraScriptable() = default;
    // What a person calls it ("Sun"); may be empty.
    virtual std::string GetScriptName() const = 0;
    virtual const UltraScriptClass& GetScriptClass() const = 0;
    // Whether `other` stands for the same thing: an object a script asks for
    // twice is two of these. Decides ==.
    virtual bool IsSameScriptObject(const IUltraScriptable& other) const { return this == &other; }
    // Null for an object of this program. One that stands for an object of
    // another program (UltraScriptExchange.h) names the connection it came by.
    virtual const void* GetScriptOrigin() const { return nullptr; }
};

// ===== FUNCTIONS =====
struct UltraScriptFunction {
    std::string name;
    std::string description;
    std::vector<UltraScriptParameter> parameters;
    UltraScriptTypeRef result = UltraScriptType::Void;
    std::function<UltraScriptValue(UltraScriptCall&)> run;
    // More arguments than parameters, each like the last one: max(1, 5, 3).
    bool anyNumber = false;
    // The parameter that stands before the dot when the function is written
    // as a command of a value - "abc".uppercase(), list.append(4); -1: it
    // cannot be.
    int receiver = -1;
};

// ===== ENVIRONMENT =====
// What a script finds when it starts: the standard library, and what the
// application adds.
class UltraScriptEnvironment {
public:
    UltraScriptEnvironment();                // the standard library is in it

    struct Global {
        std::string name;
        std::string description;
        UltraScriptValue value;
    };

    void SetGlobal(const std::string& name, UltraScriptValue value, const std::string& description);
    void AddFunction(UltraScriptFunction function);          // replaces one of the same name
    // Lists the class in the dictionary. An object works without it.
    void AddClass(const UltraScriptClass& scriptClass);

    const Global* FindGlobal(const std::string& name) const;
    const UltraScriptFunction* FindFunction(const std::string& name) const;
    const std::vector<Global>& Globals() const { return globals; }
    const std::vector<UltraScriptFunction>& Functions() const { return functions; }
    const std::vector<const UltraScriptClass*>& Classes() const { return classes; }
    size_t LibrarySize() const { return librarySize; }       // the first of Functions() are the library's

    // The dictionary as XML, in the specification's form.
    std::string DictionaryXml(const std::string& applicationName) const;
    // The same to read: a heading per class, a line per name.
    // For Natural and Classic with the words sentences are made of: line
    // width, move ... by dx, dy, make circle at centerX, centerY, radius.
    std::string DictionaryText(UltraScriptSyntax syntax = UltraScriptSyntax::Modern) const;

private:
    std::vector<Global> globals;
    std::vector<UltraScriptFunction> functions;
    std::map<std::string, size_t> functionIndex;
    std::vector<const UltraScriptClass*> classes;
    size_t librarySize = 0;
};

// The standard library: text, numbers, lists, colours and shapes.
std::vector<UltraScriptFunction> UltraScriptStandardLibrary();

// "name(shape, dx, [dy])".
std::string UltraScriptSignature(const std::string& name, const std::vector<UltraScriptParameter>& parameters, bool anyNumber = false);

// Checks `arguments` against what is declared and converts them. False with
// what is wrong with them in `error`; whoever runs a command does this first.
bool UltraScriptAcceptArguments(const std::string& name, const std::vector<UltraScriptParameter>& parameters, bool anyNumber,
                                std::vector<UltraScriptValue>& arguments, std::string& error);

// A value in a message: the text "abc", the list [1, 2], Shape "Sun", null.
std::string UltraScriptDescribe(const UltraScriptValue& value);

// The name in `known` a person probably meant by `wrong`; empty when none is
// close.
std::string UltraScriptNearestName(const std::string& wrong, const std::vector<std::string>& known);

} // namespace UltraCanvas

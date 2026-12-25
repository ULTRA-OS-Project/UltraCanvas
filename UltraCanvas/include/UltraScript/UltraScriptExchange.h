// include/UltraScript/UltraScriptExchange.h
// Objects of one program in the hands of a script that runs in another: what
// the two say to each other, as JSON, whatever carries it.
//
// In the program that is driven an UltraScriptExporter carries out what the
// script asks of its objects; in the one the script runs in an
// UltraScriptImporter makes objects that ask for it:
//
//     auto exporter = std::make_shared<UltraScriptExporter>(program);        // there
//     auto importer = UltraScriptImporter::Open("UltraPaint", exporter->Root(),   // here
//         [&](const std::string& verb, const JSONValue& arguments, JSONValue& reply, std::string& error) {
//             return exporter->Answer(verb, arguments, reply, error);        // or over a message channel
//         });
//     names.SetGlobal("paint", importer->Program(), "UltraPaint.");
//
// The script then finds the classes, properties and commands the other
// program describes itself with, checked and converted here as its own are,
// and checked again there. An object goes over as a number that stands for it
// until the script lets go of it. An object of another program is refused
// where one of this program is wanted.
//
// Verbs: get {object, property}, set {object, property, value},
// run {object, command, arguments}, same {object, other}. Each may carry
// "release", the numbers of objects nobody holds any more. The answer has
// "value", in "classes" what is in it for the first time, and in "log" what
// the command wrote.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraScript/UltraScriptObject.h"

#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace UltraCanvas {

// ===== THE PROGRAM ITSELF =====
// What application("UltraPaint") is: a class put together from what every
// application has (UltraScriptInterface.h) and what this one adds.
class UltraScriptProgramObject : public IUltraScriptable {
public:
    explicit UltraScriptProgramObject(std::string programName);

    void Add(UltraScriptProperty property);          // the first of a name stays
    void Add(UltraScriptCommand command);
    // The application's own names: its globals as properties, its functions
    // as commands, and what its global "app" can do as if it were this
    // object's.
    void AddNames(const UltraScriptEnvironment& names);
    // Whether this member is what "app" can do: it works on what the
    // application has open.
    bool IsOfTheApplication(const std::string& member) const { return ofTheApplication.count(member) > 0; }

    std::string GetScriptName() const override { return name; }
    const UltraScriptClass& GetScriptClass() const override { return described; }

private:
    struct Class : UltraScriptClass {
        using UltraScriptClass::UltraScriptClass;
        std::vector<UltraScriptProperty>& OwnProperties() { return properties; }
        std::vector<UltraScriptCommand>& OwnCommands() { return commands; }
    };
    std::string name;
    Class described;
    std::set<std::string> ofTheApplication;
};

// ===== THE DRIVEN PROGRAM'S SIDE =====
class UltraScriptExporter {
public:
    explicit UltraScriptExporter(std::shared_ptr<IUltraScriptable> program);

    // The program itself, for UltraScriptImporter::Open.
    JSONValue Root();

    // One request. False with the reason in `error`; an object that is asked
    // to do something it does not have, or with the wrong values, is refused
    // like a script's own mistake.
    bool Answer(const std::string& verb, const JSONValue& arguments, JSONValue& reply, std::string& error);

    // Before a request about an object is carried out, with the property or
    // command it is about; a reason refuses it.
    std::function<std::string(const IUltraScriptable&, const std::string& member)> onUse;

    size_t ObjectCount() const;                      // the script holds

private:
    JSONValue Encode(const UltraScriptValue& value, JSONValue& reply);
    bool Decode(const JSONValue& json, UltraScriptValue& out, std::string& error, int depth = 0) const;
    std::shared_ptr<IUltraScriptable> Find(const JSONValue& number) const;

    std::vector<std::shared_ptr<IUltraScriptable>> objects;      // by number; the program is 0
    std::set<std::string> described;                             // the classes told about
};

// ===== THE SCRIPT'S SIDE =====
class UltraScriptImporter : public std::enable_shared_from_this<UltraScriptImporter> {
public:
    using Ask = std::function<bool(const std::string& verb, const JSONValue& arguments, JSONValue& reply, std::string& error)>;

    // Null when `root` is not what an exporter wrote.
    static std::shared_ptr<UltraScriptImporter> Open(std::string application, const JSONValue& root, Ask ask);

    const std::string& Application() const { return application; }
    UltraScriptValue Program();
    // The script has ended: whatever still holds an object of it is told so.
    void Close() { ask = nullptr; }

private:
    class Object;
    struct Class;
    bool Request(const std::string& verb, JSONValue arguments, UltraScriptValue& answer, UltraScriptCall& call);
    void Learn(const JSONValue& classes);
    bool Encode(const UltraScriptValue& value, JSONValue& out, std::string& error) const;
    bool Decode(const JSONValue& json, UltraScriptValue& out, int depth = 0);

    std::string application;
    Ask ask;
    std::map<std::string, std::shared_ptr<Class>> classes;
    std::vector<int64_t> released;
    JSONValue root;
};

} // namespace UltraCanvas

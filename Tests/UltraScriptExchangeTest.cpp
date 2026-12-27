// Tests/UltraScriptExchangeTest.cpp
// The objects of one program in a script of another (UltraScriptExchange.h,
// UltraScriptApplications.h), without a message bus: every request and answer
// goes through JSON text, as it would between two processes. Part of
// UltraScriptTest.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptApplications.h"
#include "UltraScript/UltraScriptExecutor.h"
#include "UltraScript/UltraScriptWriter.h"

#include <cmath>
#include <limits>
#include <map>
#include <string>
#include <vector>

using namespace UltraCanvas;

void Check(bool ok, const std::string& what);
void TestExchange();

namespace {

using Value = UltraScriptValue;
using Type = UltraScriptType;
using Call = UltraScriptCall;

// ===== THE OTHER PROGRAM =====

struct Lamp : IUltraScriptable, std::enable_shared_from_this<Lamp> {
    std::string name;
    double watts = 40;
    Value shade;
    explicit Lamp(std::string n) : name(std::move(n)) {}
    std::string GetScriptName() const override { return name; }
    const UltraScriptClass& GetScriptClass() const override;
};

struct Room : IUltraScriptable {
    std::vector<std::shared_ptr<Lamp>> lamps{ std::make_shared<Lamp>("desk"), std::make_shared<Lamp>("floor") };
    std::string GetScriptName() const override { return "room"; }
    const UltraScriptClass& GetScriptClass() const override;
};

Value Of(const std::shared_ptr<Lamp>& lamp) {
    // A new object each time, as an application's own are: they are the same
    // by IsSameScriptObject or by address.
    return Value(std::static_pointer_cast<IUltraScriptable>(lamp));
}

const UltraScriptClass& Lamp::GetScriptClass() const {
    static const auto described = [] {
        UltraScriptClassOf<Lamp> c("Lamp", "A lamp");
        c.Property("name", Type::String, "Its name", [](Lamp& l, Call&) { return Value(l.name); }, [](Lamp& l, const Value& v, Call&) { l.name = v.Text(); });
        c.Property("watts", Type::Real, "Its power", [](Lamp& l, Call&) { return Value(l.watts); }, [](Lamp& l, const Value& v, Call& call) {
            if (v.Number() < 0) call.Fail("A lamp cannot have less than 0 watts");
            else l.watts = v.Number();
        });
        c.Property("shade", UltraScriptTypeRef(Type::Color).OrNull(), "Its shade", [](Lamp& l, Call&) { return l.shade; }, [](Lamp& l, const Value& v, Call&) { l.shade = v; });
        c.Property("place", Type::Point, "Where it is", [](Lamp&, Call&) { return Value(Point2Dd(1.5, -2)); });
        c.Property("size", Type::Rect, "How big it is", [](Lamp&, Call&) { return Value(Rect2Dd(1, 2, 3, 4)); });
        c.Property("life", Type::Real, "How long it burns", [](Lamp&, Call&) { return Value(std::numeric_limits<double>::infinity()); });
        c.Command("blink", "Blinks", {{"times", Type::Integer, "How often", true}}, UltraScriptTypeRef::Object("Lamp"), [](Lamp& l, Call& call) {
            if (call.log) call.log(l.name + " blinks " + (call.Has(0) ? call[0].ToText() : std::string("once")));
            return Of(l.shared_from_this());
        });
        return c;
    }();
    return described;
}

const UltraScriptClass& Room::GetScriptClass() const {
    static const auto described = [] {
        UltraScriptClassOf<Room> c("Room", "A room of lamps");
        c.Property("lamps", UltraScriptTypeRef::ListOf("Lamp"), "The lamps", [](Room& r, Call&) {
            std::vector<Value> all;
            for (const auto& l : r.lamps) all.push_back(Of(l));
            return Value::List(std::move(all));
        });
        c.Command("lamp", "The lamp of this name", {{"name", Type::String, "The name"}}, UltraScriptTypeRef::Object("Lamp"), [](Room& r, Call& call) {
            for (const auto& l : r.lamps) if (l->name == call[0].Text()) return Of(l);
            return call.Fail("There is no lamp called " + call[0].Text());
        });
        c.Command("total", "The watts of some lamps", {{"lamps", UltraScriptTypeRef::ListOf("Lamp"), "Which"}}, Type::Real, [](Room&, Call& call) {
            double sum = 0;
            for (const auto& l : call[0].ListValue()->items) sum += static_cast<Lamp&>(*l.ObjectValue()).watts;
            return Value(sum);
        });
        c.Command("isIn", "Whether a lamp is in this room", {{"lamp", UltraScriptTypeRef::Object("Lamp"), "Which"}}, Type::Boolean, [](Room& r, Call& call) {
            for (const auto& l : r.lamps) if (l == call[0].ObjectValue()) return Value(true);
            return Value(false);
        });
        return c;
    }();
    return described;
}

// ===== WHAT CARRIES THE REQUESTS =====

// Two applications, "House" and "Shed", each a room; both in this process.
struct Loop : IUltraScriptTransport {
    struct Other {
        std::shared_ptr<Room> room = std::make_shared<Room>();
        std::unique_ptr<UltraScriptExporter> exporter;
        int begun = 0, ended = 0;
        bool kept = false, gone = false;
        int requests = 0;
        size_t most = 0;
    };
    std::map<std::string, Other> others;
    std::string prepared;

    static JSONValue ThroughText(const JSONValue& value) {
        JSONParseResult parsed;
        JSONValue back = JSON::Parse(JSON::Serialize(value), &parsed);
        if (!parsed.success) Check(false, "JSON goes through text: " + parsed.errorMessage);
        return back;
    }

    struct Connection : IUltraScriptConnection {
        Other& other;
        JSONValue root;
        explicit Connection(Other& o) : other(o), root(ThroughText(o.exporter->Root())) {}
        const JSONValue& Root() const override { return root; }
        bool Ask(const std::string& verb, const JSONValue& arguments, JSONValue& reply, std::string& error) override {
            ++other.requests;
            if (other.gone) { error = "House is not running any more"; return false; }
            JSONValue answer;
            if (!other.exporter->Answer(verb, ThroughText(arguments), answer, error)) return false;
            other.most = std::max(other.most, other.exporter->ObjectCount());
            reply = ThroughText(answer);
            return true;
        }
        bool End(bool keep, std::string& error) override {
            if (other.gone) { error = "House is not running any more"; return false; }
            ++other.ended;
            other.kept = keep;
            return true;
        }
    };

    bool IsThisApplication(const std::string& name) const override { return name == "Tester"; }
    std::string Find(const std::string& name) const override {
        const std::string known = name == "house" ? "House" : name;
        return others.count(known) ? known : std::string();
    }
    std::shared_ptr<IUltraScriptConnection> Connect(const std::string& name, std::string& error) override {
        const auto found = others.find(Find(name));
        if (found == others.end()) { error = name + " is not running"; return nullptr; }
        Other& other = found->second;
        auto program = std::make_shared<UltraScriptProgramObject>(name);
        UltraScriptEnvironment names;
        names.SetGlobal("room", Value(std::static_pointer_cast<IUltraScriptable>(other.room)), "The room");
        UltraScriptFunction f;
        f.name = "greet";
        f.description = "Says hello";
        f.parameters = {{"who", Type::String, "Whom"}};
        f.result = Type::String;
        f.run = [name](Call& call) { return Value(name + " greets " + call[0].Text()); };
        names.AddFunction(std::move(f));
        program->AddNames(names);
        other.exporter = std::make_unique<UltraScriptExporter>(program);
        ++other.begun;
        return std::make_shared<Connection>(other);
    }
    void Prepare(const std::vector<std::string>& names, Progress, Done done) override {
        for (const auto& name : names) prepared += name + ";";
        done(names.front() == "Nobody" ? "Nobody is not running" : "");
    }
    std::vector<UltraScriptPermission> Permissions() const override { return {}; }
    bool Revoke(const UltraScriptPermission&) override { return false; }
};

struct Tester {
    std::shared_ptr<Loop> loop = std::make_shared<Loop>();
    std::vector<std::string> log;

    UltraScriptResult Run(const std::string& script, UltraScriptSyntax syntax = UltraScriptSyntax::Modern) {
        UltraScriptEnvironment names;
        names.SetGlobal("mine", Of(std::make_shared<Lamp>("mine")), "A lamp of this program");
        UltraScriptApplications others("Tester");
        others.AddTo(names);
        UltraScriptExecutor executor(names);
        executor.onLog = [this](const std::string& line) { log.push_back(line); };
        UltraScriptResult result = executor.Execute(script, syntax);
        others.End(result);
        return result;
    }
    void Is(const std::string& script, const std::string& wanted, UltraScriptSyntax syntax = UltraScriptSyntax::Modern) {
        const UltraScriptResult r = Run(script, syntax);
        Check(r.success && r.valueText == wanted, script + " -> " + wanted + (r.success ? r.valueText == wanted ? "" : " (it gave " + r.valueText + ")" : " (" + r.ErrorText() + ")"));
    }
    void Fails(const std::string& script, const std::string& wanted) {
        const UltraScriptResult r = Run(script);
        Check(!r.success && r.errorMessage.find(wanted) != std::string::npos, script + " fails: " + wanted + (r.success ? " (it gave " + r.valueText + ")" : r.errorMessage.find(wanted) == std::string::npos ? " (" + r.ErrorText() + ")" : ""));
    }
};

} // namespace

void TestExchange() {
    std::printf("\n-- the objects of another application --\n");
    Tester t;
    t.loop->others["House"];
    t.loop->others["Shed"];
    Loop::Other& house = t.loop->others["House"];
    Loop::Other& shed = t.loop->others["Shed"];

    t.Fails("application(\"House\")", "No other application can be reached from here");
    Check(!UltraScriptApplications::CanReach(), "without a transport nothing is reached");
    UltraScriptApplications::SetTransport(t.loop);
    Check(UltraScriptApplications::CanReach(), "with one, something is");

    const std::string h = "const house = application(\"House\"); ";
    t.Is(h + "house.room.lamps.length", "2");
    t.Is(h + "house.room.lamp(\"desk\").watts", "40");
    t.Is(h + "house.room.lamp(\"desk\").watts = 60; house.room.lamps[0].watts", "60");
    Check(house.room->lamps[0]->watts == 60, "it was the other application's lamp");
    Check(house.kept && house.begun == house.ended, "which was told that the script had ended, and well");
    t.Is(h + "house.greet(\"Ann\")", "House greets Ann");
    t.Is(h + "const l = house.room.lamp(\"floor\"); l.shade = \"red\"; l.shade + \" \" + (l.shade == color(\"red\"))", "#FF0000 true");
    t.Is(h + "const l = house.room.lamp(\"floor\"); l.shade = null; l.shade == null", "true");
    t.Is(h + "const l = house.room.lamp(\"floor\"); l.place.x + \" \" + l.place.y + \" \" + l.size.width + \" \" + l.size.height", "1.5 -2 3 4");
    t.Is(h + "house.room.lamp(\"floor\").life > 1e300", "true");
    t.Is(h + "house.room.total(house.room.lamps)", "100");
    t.Is(h + "house.room.isIn(house.room.lamps[1])", "true");
    t.Is(h + "house.room.lamp(\"desk\") == house.room.lamps[0]", "true");
    t.Is(h + "house.room.lamp(\"desk\") == house.room.lamps[1]", "false");
    t.Is(h + "house.room.lamp(\"desk\").blink(3).name", "desk");
    Check(!t.log.empty() && t.log.back() == "desk blinks 3", "what a command writes comes to the script's own output");
    t.Is(h + "let n = 0; for (const l of house.room.lamps) n += l.watts; n", "100");
    t.Is(h + "typeOf(house) + \" \" + house", "Program Program \"House\"");

    std::printf("\n-- mistakes --\n");
    t.Fails(h + "house.room.lamp(\"attic\")", "There is no lamp called attic");
    t.Fails(h + "house.room.lamp(\"desk\").watts = -1", "A lamp cannot have less than 0 watts");
    t.Fails(h + "house.room.lamp(\"desk\").watts = \"many\"", "watts must be real, not the text \"many\"");
    t.Fails(h + "house.room.lamp(\"desk\").wats", "Did you mean watts?");
    t.Fails(h + "house.room.lamps = []", "can only be read");
    t.Fails(h + "house.room.isIn(mine)", "isIn");
    t.Fails(h + "house.room.isIn(application(\"Shed\").room.lamps[0])", "isIn");
    t.Fails("application(\"Attic\")", "Attic is not running");
    {
        const UltraScriptResult r = t.Run("1;\n" + h + "\nhouse.room.lamp(\"attic\")");
        Check(r.errorLine == 3, "the line of the script is named: " + r.ErrorText());
        Check(!house.kept && house.begun == house.ended, "and the other application is told that it failed");
    }

    std::printf("\n-- several applications --\n");
    house.begun = shed.begun = house.ended = shed.ended = 0;
    t.Is("application(\"House\").room.lamps[0].watts = 11; application(\"Shed\").room.lamps[0].watts = 22; application(\"House\").room.lamps[0].watts", "11");
    Check(house.begun == 1 && shed.begun == 1 && house.ended == 1 && shed.ended == 1, "each is spoken to once a run");
    Check(house.room->lamps[0]->watts == 11 && shed.room->lamps[0]->watts == 22, "each its own");
    t.Is("application(\"House\") == application(\"house\")", "true");
    t.Is("application(\"Tester\").mine.name", "mine");
    t.Is("application(\"Tester\") == application(\"Tester\")", "true");
    house.room->lamps[0]->watts = 40;
    {
        const std::string script = h + "for (let i = 0; i < 3000; i++) house.room.lamps[i % 2].watts; 1";
        t.Is(script, "1");
        Check(house.most < 500, "objects the script has let go of are forgotten: " + std::to_string(house.most) + " at most");
    }
    {
        house.gone = false;
        UltraScriptEnvironment names;
        UltraScriptApplications others("Tester");
        others.AddTo(names);
        UltraScriptResult r = UltraScriptExecutor(names).Execute(h + "house.room.lamps.length");
        house.gone = true;
        others.End(r);
        Check(!r.success && r.errorMessage == "House is not running any more", "an application gone at the end makes the script fail: " + r.ErrorText());
        t.Fails(h + "house.room", "House is not running any more");
        house.gone = false;
    }

    std::printf("\n-- in the other syntaxes --\n");
    t.Is("tell application \"House\"\n  set watts of lamp \"desk\" of room to 75\n  watts of lamp \"desk\" of room\nend tell", "75", UltraScriptSyntax::Natural);
    t.Is("tell application \"House\"\n  tell room to blink lamp \"desk\"\n  greet \"Bob\"\nend tell", "House greets Bob", UltraScriptSyntax::Natural);
    t.Is("set house to application \"House\"\nset n to 0\nrepeat with l in lamps of room of house\n  set n to n + (watts of l)\nend repeat\nn", "115", UltraScriptSyntax::Natural);

    {
        UltraScriptEnvironment names;
        UltraScriptApplications others("Tester");
        others.AddTo(names);
        const std::string modern = "let paint = application(\"UltraPaint\");\npaint.window(\"Resize\").field(\"Width\").value = 800;\npaint.window(\"Resize\").button(\"OK\").click();\n";
        const std::string natural = "set paint to application \"UltraPaint\"\nset value of field \"Width\" of window \"Resize\" of paint to 800\nclick button \"OK\" of window \"Resize\" of paint\n";
        const auto there = UltraScriptWriter::Translate(modern, UltraScriptSyntax::Modern, UltraScriptSyntax::Natural, names);
        const auto back = UltraScriptWriter::Translate(natural, UltraScriptSyntax::Natural, UltraScriptSyntax::Modern, names);
        Check(there.text == natural, "written in Natural: " + there.text + there.errorMessage);
        Check(back.text == modern, "and in Modern: " + back.text + back.errorMessage);
    }

    std::printf("\n-- before the script --\n");
    const auto named = [](const std::string& script) {
        std::string all;
        for (const auto& name : UltraScriptApplications::NamedIn(script)) all += name + ";";
        return all;
    };
    Check(named("application(\"House\").room; if (1) { let a = application('Shed'); application(\"House\"); }") == "House;Shed;", "the applications a script names: " + named("application(\"House\").room; if (1) { let a = application('Shed'); application(\"House\"); }"));
    Check(named("tell application \"House\"\n  watts of lamp \"desk\" of room\nend tell") == "House;", "in Natural too: " + named("tell application \"House\"\n  watts of lamp \"desk\" of room\nend tell"));
    Check(named("const a = \"application\"; a + \"House\"").empty(), "and no others");
    std::string said = "-";
    UltraScriptApplications::Prepare({}, nullptr, [&](const std::string& refusal) { said = "ready" + refusal; });
    Check(said == "ready" && t.loop->prepared.empty(), "nothing to prepare is ready at once");
    UltraScriptApplications::Prepare({ "Tester", "House" }, nullptr, [&](const std::string& refusal) { said = "ready" + refusal; });
    Check(said == "ready" && t.loop->prepared == "House;", "the script's own application needs no preparing: " + t.loop->prepared);
    UltraScriptApplications::Prepare({ "Nobody" }, nullptr, [&](const std::string& refusal) { said = refusal; });
    Check(said == "Nobody is not running", "a refusal is passed on");

    {
        std::vector<std::string> words;
        UltraScriptEnvironment names;
        UltraScriptApplications others("Tester");
        others.AddTo(names);
        const std::string dictionary = names.DictionaryXml("Tester");
        Check(dictionary.find("\"Window\"") != std::string::npos && dictionary.find("\"Element\"") != std::string::npos && dictionary.find("choose") != std::string::npos,
              "the dictionary has what every application can do");
    }
    UltraScriptApplications::SetTransport(nullptr);
}

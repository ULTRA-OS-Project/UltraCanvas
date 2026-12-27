// Tests/UltraScriptSyntaxTest.cpp
// The Natural and Classic syntaxes of UltraScript, and the writer that turns
// a script into another syntax: what sentences mean to an object, what they
// say when they mean nothing, and that a script does the same in each of the
// three. Part of UltraScriptTest.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptExecutor.h"
#include "UltraScript/UltraScriptWriter.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

void Check(bool ok, const std::string& what);

namespace {

using Value = UltraScriptValue;
using Type = UltraScriptType;
using TypeRef = UltraScriptTypeRef;
using Call = UltraScriptCall;
using Syntax = UltraScriptSyntax;

// ===== A DRAWING TO SCRIPT =====

struct Sheet;

struct Shape : IUltraScriptable {
    std::string name;
    double x = 0, y = 0, size = 0, angle = 0, line = 1;
    Value fill;
    bool visible = true;
    Sheet* sheet = nullptr;
    std::string GetScriptName() const override { return name; }
    const UltraScriptClass& GetScriptClass() const override;
};

struct Sheet : IUltraScriptable, std::enable_shared_from_this<Sheet> {
    std::vector<std::shared_ptr<Shape>> shapes;
    std::vector<Value> selection;
    std::string GetScriptName() const override { return "Sheet"; }
    const UltraScriptClass& GetScriptClass() const override;
    std::shared_ptr<Shape> Add(const std::string& kind, double x, double y, double size) {
        auto s = std::make_shared<Shape>();
        s->name = kind + std::to_string(shapes.size() + 1);
        s->x = x; s->y = y; s->size = size;
        s->sheet = this;
        shapes.push_back(s);
        return s;
    }
};

Value Object(const std::shared_ptr<IUltraScriptable>& o) { return Value(o); }

const UltraScriptClassOf<Shape>& ShapeClass() {
    static const auto shape = [] {
        UltraScriptClassOf<Shape> c("Shape", "A shape");
        const auto number = [&c](const char* name, double Shape::* field) {
            c.Property(name, Type::Real, name, [field](Shape& s, Call&) { return Value(s.*field); }, [field](Shape& s, const Value& v, Call&) { s.*field = v.Number(); });
        };
        c.Property("name", Type::String, "Its name", [](Shape& s, Call&) { return Value(s.name); }, [](Shape& s, const Value& v, Call&) { s.name = v.Text(); });
        number("x", &Shape::x); number("y", &Shape::y); number("size", &Shape::size); number("angle", &Shape::angle); number("lineWidth", &Shape::line);
        c.Property("fill", TypeRef(Type::Color).OrNull(), "Its colour", [](Shape& s, Call&) { return s.fill; }, [](Shape& s, const Value& v, Call&) { s.fill = v; });
        c.Property("visible", Type::Boolean, "Whether it is shown", [](Shape& s, Call&) { return Value(s.visible); }, [](Shape& s, const Value& v, Call&) { s.visible = v.Boolean(); });
        c.Command("move", "Moves it", {{"dx", Type::Number, ""}, {"dy", Type::Number, ""}}, Type::Void, [](Shape& s, Call& a) { s.x += a[0].Number(); s.y += a[1].Number(); return Value(); }).Spoken("by");
        c.Command("moveTo", "Moves it there", {{"x", Type::Number, ""}, {"y", Type::Number, ""}}, Type::Void, [](Shape& s, Call& a) { s.x = a[0].Number(); s.y = a[1].Number(); return Value(); });
        c.Command("rotate", "Turns it", {{"degrees", Type::Number, ""}, {"about", Type::Point, "", true}}, Type::Void, [](Shape& s, Call& a) { s.angle += a[0].Number(); if (a.Has(1)) s.x = a[1].PointValue().x; return Value(); }).Spoken("by");
        c.Command("duplicate", "Copies it", {{"dx", Type::Number, "", true}, {"dy", Type::Number, "", true}}, TypeRef::Object("Shape"), [](Shape& s, Call& a) {
            auto copy = s.sheet->Add("copy", s.x + (a.Has(0) ? a[0].Number() : 0), s.y + (a.Has(1) ? a[1].Number() : 0), s.size);
            copy->fill = s.fill;
            return Object(copy);
        }).Spoken("by");
        c.Command("delete", "Removes it", {}, Type::Void, [](Shape& s, Call&) {
            auto& all = s.sheet->shapes;
            all.erase(std::remove_if(all.begin(), all.end(), [&s](const auto& o) { return o.get() == &s; }), all.end());
            return Value();
        });
        c.Command("toFront", "In front of the others", {}, Type::Void, [](Shape& s, Call&) {
            auto& all = s.sheet->shapes;
            const auto it = std::find_if(all.begin(), all.end(), [&s](const auto& o) { return o.get() == &s; });
            if (it != all.end()) std::rotate(it, it + 1, all.end());
            return Value();
        });
        c.Command("convertToDot", "Makes a dot of it", {}, Type::Void, [](Shape& s, Call&) { s.size = 1; return Value(); });
        c.Command("moveToShape", "Moves it to where that one is", {{"shape", TypeRef::Object("Shape"), ""}}, Type::Void, [](Shape& s, Call& a) {
            const auto& to = static_cast<Shape&>(*a[0].ObjectValue());
            s.x = to.x; s.y = to.y;
            return Value();
        });
        return c;
    }();
    return shape;
}
const UltraScriptClass& Shape::GetScriptClass() const { return ShapeClass(); }

const UltraScriptClassOf<Sheet>& SheetClass() {
    static const auto sheet = [] {
        UltraScriptClassOf<Sheet> c("Sheet", "The page");
        c.Property("width", Type::Real, "", [](Sheet&, Call&) { return Value(200); });
        c.Property("height", Type::Real, "", [](Sheet&, Call&) { return Value(100); });
        c.Property("shapes", TypeRef::ListOf("Shape"), "", [](Sheet& s, Call&) {
            std::vector<Value> all;
            for (const auto& o : s.shapes) all.push_back(Object(o));
            return Value::List(all);
        });
        c.Property("selection", TypeRef::ListOf("Shape"), "", [](Sheet& s, Call&) { return Value::List(s.selection); }, [](Sheet& s, const Value& v, Call&) { s.selection = v.ListValue()->items; });
        const std::vector<UltraScriptParameter> three = {{"x", Type::Number, ""}, {"y", Type::Number, ""}, {"size", Type::Number, ""}};
        c.Command("circle", "Draws", three, TypeRef::Object("Shape"), [](Sheet& s, Call& a) { return Object(s.Add("circle", a[0].Number(), a[1].Number(), a[2].Number())); }).Making("at");
        c.Command("square", "Draws", three, TypeRef::Object("Shape"), [](Sheet& s, Call& a) { return Object(s.Add("square", a[0].Number(), a[1].Number(), a[2].Number())); }).Making("at");
        c.Command("label", "Writes", {{"text", Type::String, ""}, {"x", Type::Number, ""}, {"y", Type::Number, ""}}, TypeRef::Object("Shape"), [](Sheet& s, Call& a) {
            auto o = s.Add("label", a[1].Number(), a[2].Number(), 0);
            o->name = a[0].Text();
            return Object(o);
        }).Making("at");
        c.Command("newShape", "Makes one of that name", {{"name", Type::String, ""}}, TypeRef::Object("Shape"), [](Sheet& s, Call& a) {
            auto o = s.Add("new", 0, 0, 0);
            o->name = a[0].Text();
            return Object(o);
        }).Making("");
        c.Command("shape", "Finds", {{"name", Type::String, ""}}, TypeRef::Object("Shape"), [](Sheet& s, Call& a) {
            for (const auto& o : s.shapes) if (o->name == a[0].Text()) return Object(o);
            return a.Fail("There is no shape called " + a[0].Text());
        });
        c.Command("group", "Counts", {{"shapes", TypeRef::ListOf("Shape"), ""}}, Type::Integer, [](Sheet&, Call& a) { return Value(static_cast<int>(a[0].ListValue()->items.size())); });
        c.Command("clearSelection", "", {}, Type::Void, [](Sheet& s, Call&) { s.selection.clear(); return Value(); });
        c.Command("selectAll", "", {}, Type::Void, [](Sheet& s, Call&) { s.selection.clear(); for (const auto& o : s.shapes) s.selection.push_back(Object(o)); return Value(); });
        return c;
    }();
    return sheet;
}
const UltraScriptClass& Sheet::GetScriptClass() const { return SheetClass(); }

UltraScriptEnvironment World(const std::shared_ptr<Sheet>& sheet) {
    UltraScriptEnvironment names;
    names.SetGlobal("document", Object(sheet), "The page");
    names.AddClass(ShapeClass());
    names.AddClass(SheetClass());
    UltraScriptFunction mm;
    mm.name = "mm";
    mm.parameters = {{"value", Type::Number, ""}};
    mm.result = Type::Real;
    mm.run = [](Call& a) { return Value(a[0].Number() * 3); };
    names.AddFunction(mm);
    return names;
}

// Everything a script did: what it wrote, what it answered, what is there.
std::string Run(const std::string& script, Syntax syntax) {
    auto sheet = std::make_shared<Sheet>();
    const auto names = World(sheet);
    UltraScriptExecutor executor(names);
    std::string out;
    executor.onLog = [&out](const std::string& line) { out += line + "\n"; };
    const auto r = executor.Execute(script, syntax);
    if (!r.success) return "ERROR " + r.ErrorText();
    if (!r.value.IsNull()) out += "= " + r.valueText + "\n";
    for (const auto& s : sheet->shapes)
        out += s->name + " " + Value(s->x).ToText() + " " + Value(s->y).ToText() + " " + Value(s->size).ToText() + " " + Value(s->angle).ToText() + " " +
               Value(s->line).ToText() + " " + s->fill.ToText() + (s->visible ? "" : " hidden") + "\n";
    out += std::to_string(sheet->selection.size()) + " selected\n";
    return out;
}

UltraScriptWritten Written(const std::string& script, Syntax from, Syntax to) { return UltraScriptWriter::Translate(script, from, to, World(std::make_shared<Sheet>())); }

void Expect(const std::string& what, const std::string& got, const std::string& wanted) {
    Check(got == wanted, what);
    if (got != wanted) std::printf("--- got\n%s--- wanted\n%s---\n", got.c_str(), wanted.c_str());
}

// ===== SENTENCES =====

void TestSentences() {
    const auto says = [](const std::string& script, const std::string& wanted) {
        std::string got = Run(script, Syntax::Natural);
        const size_t end = got.rfind("0 selected\n");
        if (end != std::string::npos && got.compare(0, 6, "ERROR ") != 0) got.erase(end);
        std::string shown = script.substr(0, 70);
        std::replace(shown.begin(), shown.end(), '\n', '|');
        Expect(shown, got, wanted);
    };
    // Values
    says("set x to 5\nset y to x * 2 + 1\nlog y", "11\n");
    says("log 7 mod 3 & \" left\"", "1 left\n");
    says("log 1 & 2", "12\n");
    says("log \"a\" & 1 + 2 & \"b\"", "a3b\n");
    says("log length of \"abc\"", "3\n");
    says("log (length of \"abc\") * 2", "6\n");
    says("log uppercase(\"abc\")", "ABC\n");
    says("log item 2 of {10, 20, 30}", "20\n");
    says("set L to {10, 20, 30}\nset i to 3\nlog item i of L\nlog item (i - 1) of L\nset item 1 of L to 5\nlog L", "30\n20\n[5, 20, 30]\n");
    says("log first item of {4, 5, 6}\nlog last item of {4, 5, 6}\nlog items 2 through 3 of {4, 5, 6}", "4\n6\n[5, 6]\n");
    says("log number of items in {4, 5, 6}\nlog count {4, 5}", "3\n2\n");
    says("log character 2 of \"abc\"", "b\n");
    says("log 5 as text & \"!\"\nlog \"12\" as integer", "5!\n12\n");
    says("log 10 mm\nlog 2.5mm + 1", "30\n8.5\n");
    says("log if 1 < 2 then \"yes\" else \"no\"", "yes\n");
    says("log -5 + 2\nlog -(2 + 3)", "-3\n-5\n");
    says("set a to missing value\nlog a is null", "true\n");
    says("log {1, {2, 3}}\nlog {}", "[1, [2, 3]]\n[]\n");
    // Comparing
    says("log 3 is 3\nlog 3 is not 3\nlog 3 is not 4", "true\nfalse\ntrue\n");
    says("log 3 is greater than 2\nlog 3 is less than or equal to 2\nlog 3 is at least 3\nlog 3 is not at most 3", "true\nfalse\ntrue\nfalse\n");
    says("log 3 \xE2\x89\xA0 4\nlog 3 \xE2\x89\xA4 4\nlog 3 /= 4", "true\ntrue\ntrue\n");
    says("log \"abc\" contains \"b\"\nlog \"abc\" does not contain \"b\"\nlog \"b\" is in \"abc\"\nlog \"abc\" starts with \"ab\"\nlog \"abc\" ends with \"ab\"", "true\nfalse\ntrue\ntrue\nfalse\n");
    says("log 2 is in {1, 2}\nlog 2 is not in {1, 2}", "true\nfalse\n");
    says("set a to 4\nset b to 4\nlog a is b\nlog a equals b\nlog a is equal to 5", "true\ntrue\nfalse\n");
    says("log true and not false\nlog false or false", "true\nfalse\n");
    // Blocks
    says("if 1 > 2 then\nlog 1\nelse if 2 > 1 then\nlog 2\nelse\nlog 3\nend if", "2\n");
    says("if 1 > 2 then log 1 else log 2\nif 2 > 1 then log 3", "2\n3\n");
    says("repeat with i from 1 to 3\nlog i\nend repeat", "1\n2\n3\n");
    says("repeat with i from 10 to 1 by -4\nlog i\nend repeat", "10\n6\n2\n");
    says("repeat with i from 0 to 1 by 0.25\nlog i\nend repeat", "0\n0.25\n0.5\n0.75\n1\n");
    says("repeat with i from 0 to 2.5\nlog i\nend repeat", "0\n1\n2\n");
    says("repeat 2 times\nlog \"x\"\nend repeat", "x\nx\n");
    says("set n to 2\nrepeat n times\nlog n\nend repeat", "2\n2\n");
    says("set n to 0\nrepeat\nset n to n + 1\nif n is 2 then next repeat\nif n > 3 then exit repeat\nlog n\nend repeat", "1\n3\n");
    says("set n to 0\nrepeat while n < 2\nset n to n + 1\nend repeat\nrepeat until n is 5\nset n to n + 1\nend repeat\nlog n", "5\n");
    says("repeat with w in {\"a\", \"b\"}\nlog w\nend repeat", "a\nb\n");
    says("set L to {}\nappend 5 to L\nset end of L to 6\nlog L", "[5, 6]\n");
    // Functions, and whose variable it is
    says("on twice(n)\nreturn n * 2\nend twice\nlog twice(4)\nlog my twice(5)", "8\n10\n");
    says("set total to 1\non add(n)\nset total to n\nset other to n\nend add\nadd(5)\nlog total", "1\n");
    says("set total to 1\non add(n)\nglobal total\nset total to total + n\nend add\nadd(5)\nlog total", "6\n");
    says("on draw dot(x)\nlog x\nend draw dot\ndrawDot(3)", "3\n");
    // Comments and long lines
    says("-- one\nlog 1 -- two\n# three\n(* four\nfive *)\nlog 2", "1\n2\n");
    says("log 1 + \xC2\xAC\n2\nlog max(1,\n2)", "3\n2\n");
    says("If 1 is 1 Then Log 5", "ERROR Line 1: There is no command or function called Log. Did you mean log?");
    // Objects
    const std::string sun = "set sun to make circle at 10, 20, 5 in document\n";
    says(sun, "circle1 10 20 5 0 1 null\n");
    says("make a new circle in document at 10, 20, 5", "= Shape \"circle1\"\ncircle1 10 20 5 0 1 null\n");
    says(sun + "set fill of sun to \"red\"\nset sun's x to sun's x + 1", "circle1 11 20 5 0 1 #FF0000\n");
    says(sun + "set line width of sun to 3\nlog line width of sun", "3\ncircle1 10 20 5 0 3 null\n");
    says(sun + "move sun by 1, 2\nmove sun to 5, 5\nrotate sun by 45 about point(7, 8)", "circle1 7 5 5 45 1 null\n");
    says(sun + "log x of shape \"circle1\" of document\nlog shape \"circle1\" of document is sun", "10\ntrue\ncircle1 10 20 5 0 1 null\n");
    says(sun + "if sun is visible then log \"seen\"\nset visible of sun to false\nif sun is not visible then log \"gone\"", "seen\ngone\ncircle1 10 20 5 0 1 null hidden\n");
    says(sun + "set n to \"circle1\"\nlog name of shape n of document", "circle1\ncircle1 10 20 5 0 1 null\n");
    says(sun + "set moon to duplicate sun\nset x of moon to 1\nset star to a duplicate of sun", "circle1 10 20 5 0 1 null\ncopy2 1 20 5 0 1 null\ncopy3 10 20 5 0 1 null\n");
    says(sun + "set moon to duplicate of sun\nset x of moon to 1\nmove moon by 0, 1", "circle1 10 20 5 0 1 null\ncopy2 1 21 5 0 1 null\n");
    says(sun + "delete sun\nlog number of shapes of document", "0\n");
    says(sun + "delete shape \"circle1\" of document", "");
    says(sun + "set name of shape \"circle1\" to \"Sun\" in document\nmove shape \"Sun\" by 1, 1 in document", "Sun 11 21 5 0 1 null\n");
    says("make label \"Hi\" at 1, 2 in document\nset n to \"Yo\"\nmake a label (n & \"!\") in document at 3, 4\nmake new shape \"A\" in document\ntell document to make new shape \"B\"",
         "= Shape \"B\"\nHi 1 2 0 0 1 null\nYo! 3 4 0 0 1 null\nA 0 0 0 0 1 null\nB 0 0 0 0 1 null\n");
    says(sun + "set moon to make circle at 1, 2, 3 in document\nbring sun to front\nconvert sun to dot\nmove sun to moon", "circle2 1 2 3 0 1 null\ncircle1 1 2 1 0 1 null\n");
    says(sun + "make circle at 1, 2, 3 in document\ntell sun\nbring to front\nconvert to dot\nmove to shape \"circle2\" of document\nend tell", "circle2 1 2 3 0 1 null\ncircle1 1 2 1 0 1 null\n");
    // Every one of them
    const std::string three = "repeat with i from 1 to 3\nmake circle at i * 10, 0, 5 in document\nend repeat\n";
    says(three + "log number of shapes of document\nlog x of every shape of document\nlog name of first shape of document\nlog x of last shape of document", "3\n[10, 20, 30]\ncircle1\n30\ncircle1 10 0 5 0 1 null\ncircle2 20 0 5 0 1 null\ncircle3 30 0 5 0 1 null\n");
    says(three + "set fill of every shape of document to \"blue\"\nmove every shape of document by 1, 1\ndelete first shape of document", "circle2 21 1 5 0 1 #0000FF\ncircle3 31 1 5 0 1 #0000FF\n");
    says("delete every shape of document", "");
    // tell
    says("tell document\nset sun to make circle at 1, 2, 3\nlog width\nlog number of shapes\ntell sun\nset x to 5\nmove by 1, 1\nlog it is sun\nlog its x\nend tell\nend tell\nlog x of sun", "200\n1\ntrue\n6\n6\ncircle1 6 3 3 0 1 null\n");
    says(sun + "tell sun to move by 1, 1\ntell sun to delete", "");
    says(three + "convert every shape of document to dot", "circle1 10 0 1 0 1 null\ncircle2 20 0 1 0 1 null\ncircle3 30 0 1 0 1 null\n");
    says(three + "tell every shape of document\nset y to x\nend tell", "circle1 10 10 5 0 1 null\ncircle2 20 20 5 0 1 null\ncircle3 30 30 5 0 1 null\n");
    says("set x to 7\n" + sun + "tell sun\nset y to my x\nset size to x\nend tell", "circle1 10 7 10 0 1 null\n");
    says(three + "tell document\nlog group shapes\nlog group {shape \"circle1\"}\nend tell", "3\n1\ncircle1 10 0 5 0 1 null\ncircle2 20 0 5 0 1 null\ncircle3 30 0 5 0 1 null\n");
    says("on size of it()\nend", "ERROR Line 1: Expected the end of the line, not \"of\"");
    says("tell document\ntell circle(1, 1, 1)\nlog width\nend tell\nend", "200\ncircle1 1 1 1 0 1 null\n");
    // Two words, one command
    const auto ends = [](const std::string& text, const std::string& tail) { return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0; };
    Check(ends(Run(three + "select all of document", Syntax::Natural), "null\n3 selected\n"), "select all of document is selectAll()");
    Check(ends(Run(three + "tell document\nselect all\nclear selection\nend tell", Syntax::Natural), "null\n0 selected\n"), "and in a tell; clear selection too");
}

void TestMistakes() {
    const auto refuses = [](const std::string& script, const std::string& wanted) {
        std::string shown = script.substr(0, 60);
        std::replace(shown.begin(), shown.end(), '\n', '|');
        Expect("refused: " + shown, Run(script, Syntax::Classic), "ERROR " + wanted);
    };
    refuses("x = 5", "Line 1: Write set ... to ... to set a value: = compares");
    refuses("set x 5", "Line 1: Expected to behind what set sets, not the end of the script");
    refuses("set 5 to x", "Line 1: Only a variable, a property or an item of a list can be set");
    refuses("if 1 is 1\nlog 1\nend if", "Line 1: Expected then behind the condition of if, not the end of the line");
    refuses("repeat 3 times\nlog 1", "Line 1: The repeat of line 1 is not closed with end repeat");
    refuses("tell document\nlog 1\nend repeat", "Line 3: Expected end tell for the tell of line 1, not end repeat");
    refuses("log 1\nend tell", "Line 2: There is nothing here for this end to close");
    refuses("let x = 5", "Line 1: Write set x to ... here");
    refuses("log 1;", "Line 1: A line ends a statement here: leave out the ;");
    refuses("document.width", "Line 1: Write \"fill of sun\" or \"sun's fill\" here, without a dot");
    refuses("log 'a'", "Line 1: Write a text in double quotes, \"like this\"");
    refuses("set end to 5", "Line 1: Expected a value, not the word \"end\"");
    refuses("log it", "Line 1: \"it\" is what a tell speaks to: there is none here");
    refuses("tell 5\nlog 1\nend tell", "Line 1: Only an object can be told something, not integer 5");
    refuses("move by 5, 5", "Line 1: Say what to move: move ... by ...");
    refuses("jump document by 5", "Line 1: A Sheet has no jump");
    refuses("set wdth of document to 5", "Line 1: A Sheet has no wdth. Did you mean width?");
    refuses("set width of document to 5", "Line 1: width of Sheet \"Sheet\" can only be read");
    refuses("make circle in document at 5", "Line 1: circle(x, y, size) takes 3 values, not 1");
    refuses("make cirle at 1, 2, 3 in document", "Line 1: A Sheet has no cirle. Did you mean circle?");
    refuses("set document to 5", "Line 1: document belongs to the application and cannot be set");
    refuses("try\nlog 1\nend try", "Line 1: try is not part of UltraScript: a script that fails changes nothing");
    refuses("log (1, 2)", "Line 1: Between ( and ) stands one value; a list is written {1, 2}");
    refuses("tell null to log 1", "Line 1: There is nothing here to tell: it is null");
}

// ===== THE SAME SCRIPT IN EACH SYNTAX =====

const char* const kScripts[] = {
    "// A ring of circles.\n"
    "const x = document.width / 2;\n"
    "const y = document.height / 2;\n"
    "const r = mm(5);\n"
    "const ring = [];\n"
    "\n"
    "for (let angle = 0; angle < 360; angle += 30) {\n"
    "    const a = radians(angle);\n"
    "    const dot = document.circle(x + r * round(cos(a)), y + r * round(sin(a)), mm(10)); // a dot\n"
    "    dot.fill = hsl(angle, 80, 55);\n"
    "    ring.append(dot);\n"
    "}\n"
    "document.selection = ring;\n"
    "log(\"Drew \" + ring.length + \" circles\");\n",

    "let sun = document.circle(10, 10, 5);\nsun.fill = \"red\";\nsun.move(5, 5);\nsun.moveTo(1, 2);\nsun.rotate(45, point(3, 4));\nsun.rotate(5);\nsun.lineWidth = 3;\n"
    "let copy = sun.duplicate(10);\ncopy.delete();\nif (!sun.visible || sun.fill == null) log(\"no\"); else if (sun.x > 2 && sun.visible) { log(\"yes\"); } else { log(\"?\"); }\n",

    "for (let i = 0; i < 5; i++) { if (i == 1) continue; if (i == 4) break; log(i); }\n"
    "for (let i = 5; i > 0; i -= 2) log(i);\nfor (let i = 0; i <= 1; i += 0.5) log(i);\nfor (i in range(3)) log(i);\nfor (i in range(1, 7, 2)) log(i);\n"
    "const list = [1, 2, 3];\nfor (let i = 0; i < list.length; i++) log(list[i] * 2);\nfor (let i = list.length - 1; i >= 0; i--) { log(list[i]); }\n"
    "for (let i = 1; i < 100; i *= 3) { if (i == 9) continue; log(i); }\nlet n = 0;\nwhile (true) { n++; if (n > 3) break; }\nwhile (n < 10) n += 4;\nwhile (!(n > 20)) { n += 1 }\nlog(n);\n",

    "let total = 0;\nfunction add(n, times) {\n    let sum = 0;\n    for (_ in range(times)) sum += n;\n    total += sum;\n    counted = times;\n    return sum;\n}\n"
    "log(add(2, 3) + add(1, 1));\nlog(total);\nlog(counted);\nadd(1, 1)\n",

    "const a = [3, 1, 2];\na.sort();\nlog(a[0] + a[1] * (a[2] - 1));\nlog(-a[0] - -2);\nlog(1 - (2 - 3));\nlog((1 + 2) * 3 % 4);\nlog(\"a\" + 1 + 2 + (1 + 2));\nlog(1 + 2 + \"a\");\n"
    "log(a.contains(2) ? \"in\" : \"out\");\nlog(\"abc\".startsWith(\"a\") && !\"abc\".contains(\"z\"));\nlog(\"tab\\t\\\"q\\\" \\\\ \\u20AC\");\nlog(a.sort()[0]);\nlog((1 < 2) == true);\nlog([[1, 2], [3]][0][1]);\na[1] = 7;\na[2] += 1;\nlog(a);\n",

    "let x = 1;\n{ let x = 2; log(x); }\nif (x == 1) { let x = 3; x += 1; log(x); }\nlog(x);\nlet to = 4, end = 5;\nlog(to + end);\nfunction set(of) { return of * 2 }\nlog(set(to));\n",

    "document.circle(1, 1, 1);\ndocument.square(2, 2, 2);\ndocument.shape(\"circle1\").x += 10;\ndocument.shape(\"square2\").name = \"it\";\nfor (s in document.shapes) { s.fill = \"blue\"; s.visible = !s.visible; if (s.visible) s.delete(); }\n"
    "document.selectAll();\nlog(document.selection.length);\ndocument.clearSelection();\nlog(document.shapes[0].name + document.shapes[1].name);\nlog(document.group(document.shapes));\nlog(last(document.shapes).x);\n",

    "const a = document.circle(1, 2, 3);\nconst b = document.label(\"Hi\", 4, 5);\na.toFront();\na.convertToDot();\na.moveToShape(b);\nb.toFront();\nb.angle = 5;\ndocument.label(b.name + 1, a.x + 1, 6);\n"
    "document.newShape(\"N\");\ndocument.newShape(b.name).toFront();\nfor (s in document.shapes) { s.convertToDot(); s.toFront(); s.moveToShape(a); s.moveTo(s.x + 1, 2); }\n",

    "let width = 5;\nlet name = \"n\";\ndocument.circle(width, width, width);\ndocument.circle(width + 1, document.width, width);\nconst c = document.shapes[1];\nlet y = 9;\nc.x = y;\nc.y = width;\nc.name = name + c.name;\nlog(width);\n",
};

// The same in sentences, for the way back.
const char* const kSentences[] = {
    "tell document\n    set sun to make circle at 10, 10, 5 -- the sun\n    tell sun\n        set fill to \"red\"\n        move by 5, 5\n        move to 1, 2\n    end tell\n    select all\nend tell\n",
    "repeat with i from 1 to 4\n    make circle at i, 0, 5 in document\nend repeat\nset fill of every shape of document to \"red\"\ntell every shape of document\n    set y to x\n    if it is visible then move by 1, 1\nend tell\ndelete first shape of document\nset n to \"circle2\"\nlog x of shape n of document\n",
    "on draw(n)\n    if n > 1 then\n        set size to 1\n    else\n        set size to 2\n    end if\n    tell document to make circle at n, n, size\nend draw\nset size to 9\nrepeat 2 times\n    draw(1)\n    draw(2)\nend repeat\nlog size\n",
    "set L to {3, 1, 2}\nset end of L to 0\nrepeat with i from 1 to count L\n    log item i of L\nend repeat\nlog L as text & \"!\"\nlog items 1 through 2 of L\n",
    "tell circle(1, 2, 3) of document\n    set x to 5\n    set moon to duplicate\n    log name of moon\nend tell\n",
};

void TestTranslation() {
    const auto name = [](Syntax s) { return std::string(UltraScriptSyntaxName(s)); };
    const bool show = std::getenv("ULTRASCRIPT_SHOW") != nullptr;
    const auto same = [&](const std::string& script, Syntax from, const std::string& what) {
        const std::string wanted = Run(script, from);
        Check(wanted.compare(0, 6, "ERROR ") != 0, what + " runs" + (wanted.compare(0, 6, "ERROR ") == 0 ? ": " + wanted : std::string()));
        for (const Syntax to : { Syntax::Modern, Syntax::Natural, Syntax::Classic }) {
            if (to == from) continue;
            const auto w = Written(script, from, to);
            Check(w.success, what + " can be written in " + name(to) + (w.success ? std::string() : ": line " + std::to_string(w.errorLine) + ": " + w.errorMessage));
            if (!w.success) continue;
            if (show) std::printf("===== %s\n%s", name(to).c_str(), w.text.c_str());
            Expect(what + " does the same in " + name(to), Run(w.text, to), wanted);
            Check(UltraScriptParser::SyntaxOf(w.text, to) == to, what + " is known to be " + name(to));
            // And from there on.
            for (const Syntax then : { Syntax::Modern, Syntax::Natural, Syntax::Classic }) {
                if (then == to) continue;
                const auto again = Written(w.text, to, then);
                Expect(what + ", " + name(to) + " and then " + name(then), again.success ? Run(again.text, then) : "ERROR " + std::to_string(again.errorLine) + " " + again.errorMessage + "\n" + w.text, wanted);
                if (again.success && then != Syntax::Modern) continue;
                // Once in Modern and back, it stays as it is.
                const auto back = Written(again.text, Syntax::Modern, to);
                Expect(what + ", " + name(to) + " stays as it is", back.text, w.text);
            }
        }
    };
    int i = 0;
    for (const char* script : kScripts) same(script, Syntax::Modern, "Script " + std::to_string(++i));
    for (const char* script : kSentences) same(script, Syntax::Classic, "Sentences " + std::to_string(++i));
}

} // namespace

void TestSyntaxes() {
    TestSentences();
    TestMistakes();
    TestTranslation();
}

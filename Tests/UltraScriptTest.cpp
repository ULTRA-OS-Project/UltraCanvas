// Tests/UltraScriptTest.cpp
// UltraScript without an application: the Modern syntax (what it takes and
// what it says about what it does not), values and their conversions, the
// standard library, an object with properties and commands, the limits that
// stop a script that would never end, the dictionary, and the recorder that
// writes a script. Headless.
//
// Usage: UltraScriptTest
// Exit code is the number of failed checks (at most 100).
// Version: 1.3.0 - objects of another application (UltraScriptExchangeTest.cpp)
// Version: 1.2.0 - Natural and Classic, and one syntax written in another (UltraScriptSyntaxTest.cpp)
// Version: 1.1.0 - the recorder
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptExecutor.h"
#include "UltraScript/UltraScriptRecorder.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace UltraCanvas;

static int failures = 0;

void Check(bool ok, const std::string& what);
void Check(bool ok, const std::string& what) {
    if (!ok) { ++failures; std::printf("FAIL: %s\n", what.c_str()); }
    else std::printf("  ok: %s\n", what.c_str());
}

void TestSyntaxes();        // UltraScriptSyntaxTest.cpp
void TestExchange();        // UltraScriptExchangeTest.cpp

namespace {

// ===== AN OBJECT TO SCRIPT =====

struct Lamp : IUltraScriptable {
    std::string name;
    bool lit = false;
    double watts = 40;
    UltraScriptValue shade;                  // a colour, or null
    int blinks = 0;
    explicit Lamp(std::string n) : name(std::move(n)) {}
    std::string GetScriptName() const override { return name; }
    const UltraScriptClass& GetScriptClass() const override;
};

const UltraScriptClassOf<Lamp>& LampClass() {
    static const auto lamp = [] {
        UltraScriptClassOf<Lamp> c("Lamp", "A lamp & its shade");
        c.Property("name", UltraScriptType::String, "Its name", [](Lamp& l, UltraScriptCall&) { return UltraScriptValue(l.name); });
        c.Property("on", UltraScriptType::Boolean, "Whether it is lit",
                   [](Lamp& l, UltraScriptCall&) { return UltraScriptValue(l.lit); },
                   [](Lamp& l, const UltraScriptValue& v, UltraScriptCall&) { l.lit = v.Boolean(); });
        c.Property("watts", UltraScriptType::Real, "Its power",
                   [](Lamp& l, UltraScriptCall&) { return UltraScriptValue(l.watts); },
                   [](Lamp& l, const UltraScriptValue& v, UltraScriptCall& call) {
                       if (v.Number() < 0) { call.Fail("A lamp cannot have less than 0 watts"); return; }
                       l.watts = v.Number();
                   });
        c.Property("shade", UltraScriptTypeRef(UltraScriptType::Color).OrNull(), "The colour of its shade; null without one",
                   [](Lamp& l, UltraScriptCall&) { return l.shade; },
                   [](Lamp& l, const UltraScriptValue& v, UltraScriptCall&) { l.shade = v; });
        c.Command("blink", "Goes off and on", {{"times", UltraScriptType::Integer, "How often; once when left out", true}}, UltraScriptTypeRef::Object("Lamp"),
                  [](Lamp& l, UltraScriptCall& call) -> UltraScriptValue {
                      l.blinks += call.Has(0) ? static_cast<int>(call[0].Integer()) : 1;
                      return {};
                  });
        return c;
    }();
    return lamp;
}

const UltraScriptClass& Lamp::GetScriptClass() const { return LampClass(); }

struct Room {
    std::shared_ptr<Lamp> lamp = std::make_shared<Lamp>("Desk");
    UltraScriptEnvironment names;
    std::string output;
    UltraScriptLimits limits;

    Room() {
        names.SetGlobal("lamp", UltraScriptValue(UltraScriptValue::ObjectPtr(lamp)), "The lamp on the desk");
        UltraScriptFunction half;
        half.name = "half";
        half.description = "Half of a number";
        half.parameters = {{"number", UltraScriptType::Real, "The number"}};
        half.result = UltraScriptType::Real;
        half.run = [](UltraScriptCall& c) { return UltraScriptValue(c[0].Number() / 2); };
        names.AddFunction(half);
        names.AddClass(LampClass());
    }

    UltraScriptResult Run(const std::string& script) {
        output.clear();
        UltraScriptExecutor executor(names);
        executor.limits = limits;
        executor.onLog = [this](const std::string& line) { output += line + "\n"; };
        return executor.Execute(script);
    }
};

// The script's answer as text; what went wrong when it fails.
std::string Answer(const std::string& script) {
    Room room;
    const UltraScriptResult r = room.Run(script);
    return r.success ? r.valueText : "! " + r.ErrorText();
}

void Is(const std::string& script, const std::string& expected) {
    const std::string got = Answer(script);
    std::string shown = script;
    std::replace(shown.begin(), shown.end(), '\n', '|');
    if (shown.size() > 90) shown = shown.substr(0, 90) + "...";
    Check(got == expected, shown + "  ->  " + expected + (got == expected ? "" : "   (got: " + got + ")"));
}

// Fails, on that line, with a message that has these words.
void Refuses(const std::string& script, int line, const std::string& words, const std::string& type = "") {
    Room room;
    const UltraScriptResult r = room.Run(script);
    std::string shown = script;
    std::replace(shown.begin(), shown.end(), '\n', '|');
    if (shown.size() > 90) shown = shown.substr(0, 90) + "...";
    const bool ok = !r.success && r.errorLine == line && r.errorMessage.find(words) != std::string::npos && (type.empty() || r.errorType == type);
    Check(ok, "refused: " + shown + "  ->  " + words +
              (ok ? "" : "   (got: " + (r.success ? "success, " + r.valueText : r.errorType + ", " + r.ErrorText()) + ")"));
}

std::string Repeat(const std::string& text, int times) {
    std::string out;
    for (int i = 0; i < times; ++i) out += text;
    return out;
}

} // namespace

int main() {
    std::printf("== Natural and Classic ==\n");
    TestSyntaxes();
    TestExchange();
    std::printf("== numbers and text ==\n");
    Is("1 + 2 * 3", "7");
    Is("(1 + 2) * 3", "9");
    Is("10 - 4 - 3", "3");
    Is("7 / 2", "3.5");
    Is("6 / 2", "3");
    Is("typeOf(6 / 2)", "integer");
    Is("typeOf(6.0 / 2)", "real");
    Is("7 % 4", "3");
    Is("-7 % 4", "-3");
    Is("-2 * -3", "6");
    Is("0.1 + 0.2", "0.3");
    Is("0x10", "16");
    Is("1e3", "1000");
    Is(".5 * 2", "1");
    Is("9223372036854775807 + 1 > 9000000000000000000", "true");
    Is("\"a\" + 1 + 2", "a12");
    Is("1 + 2 + 'a'", "3a");
    Is("\"5\" * 2", "10");
    Is("'it\\'s' + \"\\n\" + \"\\u20AC\" + \"\\u{1F600}\"", "it's\n\xE2\x82\xAC\xF0\x9F\x98\x80");
    Is("1 < 2 && 2 < 3", "true");
    Is("\"b\" > \"a\"", "true");
    Is("1 == 1.0", "true");
    Is("\"1\" == 1", "false");
    Is("null == false", "false");
    Is("1 === 1 && 1 !== 2", "true");
    Is("null || \"other\"", "other");
    Is("!0", "true");
    Is("5 > 3 ? \"yes\" : \"no\"", "yes");
    Is("false ? 1 : true ? 2 : 3", "2");
    Is("pi > 3.14 && pi < 3.15", "true");

    std::printf("== statements ==\n");
    Is("let a = 1, b = 2\na + b", "3");
    Is("a = 5; a += 2; a *= 3; a -= 1; a /= 4; a", "5");
    Is("let i = 1; let j = i++ + ++i; j + \" \" + i", "4 3");
    Is("let t = 0; for (let i = 0; i < 5; i++) { if (i == 3) continue; t += i } t", "7");
    Is("let t = 0; for (i in range(1, 100)) { if (i > 4) break; t += i }\nt", "10");
    Is("let t = \"\"; for (const c of \"a\xC3\xA4z\") t = c + t; t", "z\xC3\xA4" "a");
    Is("let n = 0\nwhile (n < 10) n++\nn", "10");
    Is("let n = 3; let r = \"\"\nif (n == 1) r = \"one\"\nelse if (n == 3) r = \"three\"\nelse { r = \"many\" }\nr", "three");
    Is("function twice(x) { return x * 2 }\ntwice(twice(4))", "16");
    Is("function f(n) { if (n <= 1) return 1; return n * f(n - 1) }\nf(20)", "2432902008176640000");
    Is("f(3)\nfunction f(n) { return n + 1 }", "");                      // the function last: no answer
    Is("let r = later(3); r\nfunction later(n) { return n + 1 }", "");
    Is("function f() { let a = 1; g(); return a }\nfunction g() { let a = 2 }\nf()", "1");
    Is("let count = 0; function add() { count += 1 }\nadd(); add(); count", "2");
    Is("function f(a, b) { return b == null }\nf(1)", "true");
    Is("if (true) { var wide = 4 }\nwide", "4");
    Is("let x = 1; { let x = 2 }\nx", "1");
    Is("let i = 7; for (let i = 0; i < 2; i++) { }\ni", "7");
    Is("return 5\nlog(\"never\")", "5");
    Is("for (i in range(9)) { if (i == 4) return i }", "4");
    Is("let a = 1 // one\n/* two\nlines */ let b = 2\na + b", "3");
    Is("let list = [1, 2]\n[3, 4]", "[3, 4]");                            // a new line starts a new statement
    Is("\"abc\"\n  .uppercase()\n  .length", "3");                        // unless it begins with a dot
    Is("a = b = 3; a + b", "6");
    Is("let x = 3; x = 4", "");                                           // setting something is no answer
    Is("", "");
    Is("\xEF\xBB\xBF" "1 + 1\r\n", "2");

    std::printf("== lists ==\n");
    Is("let l = [3, 1, 2]; l.append(5); l[0] = 9; l", "[9, 1, 2, 5]");
    Is("let a = [1]; let b = a; append(b, 2); a.length", "2");            // the same list
    Is("[1, [2, \"x\"], null]", "[1, [2, \"x\"], null]");
    Is("[1, 2] == [1, 2.0]", "true");
    Is("range(3) + \"\"", "[0, 1, 2]");
    Is("range(1, 2, 0.25)", "[1, 1.25, 1.5, 1.75]");
    Is("range(3, 0, -1)", "[3, 2, 1]");
    Is("range(0, 1, 0.1).length", "10");
    Is("[3, 1, 2].sort()", "[1, 2, 3]");
    Is("[\"b\", \"a\"].sort().join(\"-\")", "a-b");
    Is("[1, 2, 3].reverse()", "[3, 2, 1]");
    Is("[1, 2, 3, 4].slice(1, 3)", "[2, 3]");
    Is("first([4, 5]) + last([4, 5]) + item(1, [4, 5])", "14");
    Is("let l = [1, 2, 3]; let gone = l.removeItem(1); gone + \": \" + l", "2: [1, 3]");
    Is("[1, 3].insert(1, 2)", "[1, 2, 3]");
    Is("[1, \"red\"].contains(\"red\") && ![1].contains(2)", "true");
    Is("max(3, 9, 4) - min([3, 9, 4])", "6");
    Is("let l = [1, 2]; for (x in l) l.append(x); l", "[1, 2, 1, 2]");    // goes through the list as it was

    std::printf("== the library ==\n");
    Is("\"Gr\xC3\xBC\xC3\x9F" "e\".length()", "5");
    Is("\"\xC3\xBC" "ber \xD0\xB6 \xCE\xB1\".uppercase()", "\xC3\x9C" "BER \xD0\x96 \xCE\x91");
    Is("\"\xC3\x9C" "BER \xD0\x96 \xCE\x91 \xC5\xBD\".lowercase()", "\xC3\xBC" "ber \xD0\xB6 \xCE\xB1 \xC5\xBE");
    Is("substring(\"h\xC3\xA4llo\", 1, 3)", "\xC3\xA4l");
    Is("\"hello\"[1]", "e");
    Is("\"a-b-c\".replace(\"-\", \"\")", "abc");
    Is("\"a,b,,c\".split(\",\").length", "4");
    Is("\"abc\".split(\"\")", "[\"a\", \"b\", \"c\"]");
    Is("\"  x \".trim() + \"|\"", "x|");
    Is("\"filename.svg\".endsWith(\".svg\") && \"filename.svg\".startsWith(\"file\")", "true");
    Is("\"h\xC3\xA4llo\".indexOf(\"l\")", "2");
    Is("round(2.5) + \" \" + round(-2.5) + \" \" + round(3.14159, 2)", "3 -3 3.14");
    Is("floor(-1.5) + ceil(-1.5)", "-3");
    Is("abs(-3) + abs(-1.5)", "4.5");
    Is("sqrt(16) + pow(2, 10)", "1028");
    Is("round(sin(radians(30)), 6)", "0.5");
    Is("round(degrees(atan2(1, 1)))", "45");
    Is("toInt(\"42\") + toInt(3.9) + toInt(true)", "46");
    Is("toReal(\"2.5\") * 2", "5");
    Is("toBool(\"false\")", "false");
    Is("let ok = true; for (i in range(200)) { let r = random(1, 6); if (r < 1 || r > 6) ok = false }\nok", "true");
    Is("let r = random(); r >= 0 && r < 1", "true");
    Is("rgb(255, 128, 0)", "#FF8000");
    Is("rgb(255, 0, 0, 128)", "#FF000080");
    Is("color(\"cornflowerblue\") == \"#6495ED\"", "true");
    Is("hsl(120, 100, 50) + \" \" + hsl(0, 0, 100) + \" \" + hsl(210, 100, 50)", "#00FF00 #FFFFFF #0080FF");
    Is("color(\"rgb(1, 2, 3)\").blue", "3");
    Is("point(1.5, 2).x", "1.5");
    Is("rect(10, 20, 30, 40).right + rect(10, 20, 30, 40).centerY", "80");

    std::printf("== an object ==\n");
    Is("lamp.on = true; lamp.on", "true");
    Is("lamp.watts = \"60\"; lamp.watts += 15; lamp.watts", "75");
    Is("lamp.shade = \"red\"; lamp.shade", "#FF0000");
    Is("lamp.shade = \"red\"; lamp.shade == \"red\"", "true");
    Is("lamp.shade = \"red\"; lamp.shade = null; lamp.shade == null", "true");
    Is("lamp", "Lamp \"Desk\"");
    Is("typeOf(lamp)", "Lamp");
    Is("half(9)", "4.5");
    {
        Room room;
        const UltraScriptResult r = room.Run("lamp.blink(); lamp.blink(3); log(\"done\", 2, lamp.on)");
        Check(r.success && room.lamp->blinks == 4 && r.commandsExecuted == 2, "commands run, with and without their optional value, and are counted");
        Check(room.output == "done 2 false\n", "log writes its values with a space between them");
        Check(r.executionTime >= 0 && r.errorLine == 0 && r.ErrorText().empty(), "a run that went well carries no error");
    }

    std::printf("== what is refused ==\n");
    Refuses("let a = 1\nlet b = (2 + 3\nlet c = 4", 3, "Expected )", "SyntaxError");
    Refuses("let a = 1 let b = 2", 1, "Expected ; or a new line", "SyntaxError");
    Refuses("log(\"open)\nlog(1)", 1, "not closed with a quote", "SyntaxError");
    Refuses("/* open", 1, "not closed with */", "SyntaxError");
    Refuses("if (a = 1) { }", 1, "Write == to compare", "SyntaxError");
    Refuses("while (true) {\n  let a = 1\n", 1, "not closed with }", "SyntaxError");
    Refuses("break", 1, "inside a loop", "SyntaxError");
    Refuses("let for = 1", 1, "word of the language", "SyntaxError");
    Refuses("new Lamp()", 1, "Leave out new", "SyntaxError");
    Refuses("let f = x => x", 1, "=> is not part of UltraScript", "SyntaxError");
    Refuses("let s = `text`", 1, "\"quotes\"", "SyntaxError");
    Refuses("log(\xE2\x80\x9Chi\xE2\x80\x9D)", 1, "straight quotes", "SyntaxError");
    Refuses("let w = 10mm", 1, "write mm(10)", "SyntaxError");
    Refuses("1 = 2", 1, "can be set", "SyntaxError");
    Refuses("f(1)++", 1, "can be set", "SyntaxError");
    Refuses("if (true) { function f() { } }", 1, "top level", "SyntaxError");
    Refuses("let o = { a: 1 }", 1, "not part of UltraScript", "SyntaxError");
    Refuses("const c", 1, "needs its value", "SyntaxError");
    Refuses("function f() { }\nfunction f() { }", 2, "two functions", "SyntaxError");
    Refuses("log(1)\n  colour = lanp.on", 2, "no variable called lanp. Did you mean lamp?");
    Refuses("lamp.wats", 1, "A Lamp has no wats. Did you mean watts?");
    Refuses("lamp.blinc()", 1, "Did you mean blink?");
    Refuses("lgo(1)", 1, "no function called lgo. Did you mean log?");
    Refuses("lamp.name = \"x\"", 1, "can only be read");
    Refuses("lamp.on()", 1, "without ( )");
    Refuses("lamp.blink", 1, "write blink([times])");
    Refuses("lamp.blink(1, 2)", 1, "takes at most 1 value, not 2", "TypeError");
    Refuses("lamp.blink(\"often\")", 1, "times of blink([times]) must be integer, not the text \"often\"", "TypeError");
    Refuses("lamp.shade = \"blurple\"", 1, "shade must be color or null", "TypeError");
    Refuses("lamp.watts = -1", 1, "less than 0 watts");
    Refuses("lamp = 3", 1, "belongs to the application");
    Refuses("const c = 1\nc = 2", 2, "is a const");
    Refuses("[1, 2][2]", 1, "numbered 0 to 1");
    Refuses("[1, 2][-1]", 1, "There is no item -1");
    Refuses("[1, 2][0.5]", 1, "by its number", "TypeError");
    Refuses("let l = [1]; l[1] = 2", 1, "append(list, value)");
    Refuses("let p = point(1, 2); p.x = 3", 1, "make a new point", "TypeError");
    Refuses("1 / 0", 1, "divided by 0");
    Refuses("[1] + 2", 1, "append(list, value)", "TypeError");
    Refuses("\"a\" * 2", 1, "not the text \"a\"", "TypeError");
    Refuses("for (i in 5) { }", 1, "range(5)", "TypeError");
    Refuses("null.x", 1, "it is null", "TypeError");
    Refuses("substring(\"a\")", 1, "at least 2 values, not 1", "TypeError");
    Refuses("[2, \"a\"].sort()", 1, "can be sorted");
    Refuses("let l = [1]; l.append(l)", 1, "cannot hold itself");
    Refuses("let a = []; let b = [a]; a.append([b])", 1, "cannot hold itself");
    {
        Room room;
        UltraScriptExecutor executor(room.names);
        const UltraScriptResult r = executor.Execute("tell lamp to blink", UltraScriptSyntax::Natural);
        Check(r.success, "a sentence is read in the Natural syntax: " + r.errorMessage);
        Check(!executor.Execute("log(\"\xFF\xFE\")").success, "bytes that are no text are refused");
        const UltraScriptResult at = executor.Execute("let a = 1\nlet \xC3\xA4 = b");
        Check(at.errorLine == 2 && at.errorColumn == 9, "an error's column counts characters, not bytes");
    }

    std::printf("== limits ==\n");
    Refuses("function f() { return f() }\nf()", 1, "call");                // by depth or by the stack
    Refuses(Repeat("(", 5000) + "1" + Repeat(")", 5000), 1, "too deeply nested", "SyntaxError");
    Refuses("let a = 1" + Repeat(" + 1", 5000), 1, "too deeply nested", "SyntaxError");
    Refuses(Repeat("-", 5001).replace(1, 5000, Repeat(" -", 2500)) + "1", 1, "too deeply nested", "SyntaxError");
    Refuses("let s = \"0123456789\"; while (true) s += s", 1, "too long");
    Refuses("range(1e9)", 1, "too long");
    Is("let l = []; for (i in range(20000)) l = [l]; l.length", "1");      // a chain of lists comes apart without a deep stack
    Check(Answer("let l = [1]; for (i in range(40)) l = [l, l]; l").size() < 400000, "lists that hold the same list again and again print a part");
    {
        Room room;
        room.limits.seconds = 0.2;
        const UltraScriptResult r = room.Run("while (true) { }");
        Check(!r.success && r.errorType == "Stopped" && r.executionTime < 5, "a loop without an end is stopped by the clock");
        room.limits = UltraScriptLimits();
        room.limits.logLines = 5;
        room.Run("for (i in range(100)) log(i)");
        Check(std::count(room.output.begin(), room.output.end(), '\n') == 6 && room.output.find("cut off") != std::string::npos, "endless output is cut off, and says so");
        UltraScriptExecutor executor(room.names);
        int asked = 0;
        executor.onKeepRunning = [&asked]() { return ++asked < 3; };
        const UltraScriptResult stopped = executor.Execute("while (true) { }");
        Check(!stopped.success && stopped.errorType == "Stopped" && asked == 3, "the application can stop a script");
    }

    std::printf("== the dictionary ==\n");
    {
        Room room;
        const std::string xml = room.names.DictionaryXml("Test");
        Check(xml.find("<class name=\"Lamp\" description=\"A lamp &amp; its shade\">") != std::string::npos, "the XML lists a class, its text escaped");
        Check(xml.find("<property name=\"shade\" type=\"color or null\" access=\"rw\">") != std::string::npos &&
              xml.find("<property name=\"name\" type=\"string\" access=\"r\">") != std::string::npos, "and its properties with type and access");
        Check(xml.find("<parameter name=\"times\" type=\"integer\" optional=\"true\"") != std::string::npos, "and its commands with their parameters");
        Check(xml.find("<global name=\"lamp\" type=\"Lamp\"") != std::string::npos && xml.find("<command name=\"half\"") != std::string::npos,
              "and the application's own names and functions");
        const std::string text = room.names.DictionaryText();
        Check(text.find("blink([times]) -> Lamp") != std::string::npos && text.find("on: boolean") != std::string::npos, "the text to read lists the same");
        bool described = true;
        for (const auto& f : room.names.Functions()) {
            if (f.description.empty()) described = false;
            for (const auto& p : f.parameters) if (p.description.empty()) described = false;
        }
        Check(described, "every library function and parameter is described");
    }

    std::printf("== the recorder ==\n");
    {
        using Rec = UltraScriptRecorder;
        const auto writes = [](const Rec& r, const std::string& expected, const std::string& what) {
            const std::string script = r.Script();
            Check(script == expected, what + (script == expected ? "" : "\n--- written\n" + script + "--- expected\n" + expected));
        };
        const auto made = [](const std::string& key, const std::string& word) {
            Rec::Step step("Draw");
            step.Make(key, word, "draw." + word + "()");
            return step;
        };
        const auto edit = [](Rec::Keys keys, std::vector<std::string> lines, const std::string& label = "Change") {
            Rec::Step step(label);
            step.Edit(std::move(keys), std::move(lines));
            return step;
        };
        const auto reach = [](const std::string& key) { return key == "far" ? Rec::Reach() : Rec::Reach{ "find(" + Rec::Text(key) + ")", "lamp" }; };

        Check(Rec::Text("a \"b\"\\\n\x01") == "\"a \\\"b\\\"\\\\\\n\\u0001\"" && Answer(Rec::Text("a \"b\"\\\n")) == "a \"b\"\\\n", "a text is written so that a script reads the same");
        Check(Rec::Number(2.0) == "2" && Rec::Number(-0.00001) == "0" && Rec::Number(1.23456) == "1.2346" && Rec::Number(0.123456789, 6) == "0.123457", "numbers without needless digits");
        Check(Rec::Colour(Color(255, 128, 0)) == "\"#FF8000\"", "a colour");

        Rec r;
        r.onReach = reach;
        Check(r.Script().empty() && r.StepCount() == 0, "nothing recorded, nothing written");
        r.Add(made("1", "disc"));
        writes(r, "draw.disc();\n", "what nothing speaks of again gets no name");
        r.Add(edit({ "1" }, { ".size = 1" }));
        r.Add(made("2", "disc"));
        r.Add(edit({ "2", "1" }, { ".size = 2" }));
        writes(r, "const disc1 = draw.disc();\ndisc1.size = 1;\nconst disc2 = draw.disc();\nfor (shape in [disc2, disc1]) shape.size = 2;\n", "objects are named and numbered; one thing said to several is a loop");
        r.Add(edit({ "2" }, { ".size = 3", ".on = true" }));
        r.Add(edit({ "2" }, { ".size = 4" }));
        Check(r.Script().find("disc2.on = true;\ndisc2.size = 4;\n") != std::string::npos && r.Script().find("size = 3") == std::string::npos, "a property set again at once is said once: " + r.Script());
        r.Add(edit({ "2" }, { ".on = null" }));
        r.Add(edit({ "2" }, { ".size = 5" }));
        Check(r.Script().find("disc2.size = 4;\ndisc2.on = null;\ndisc2.size = 5;\n") != std::string::npos, "but not across one set to null, which can change others");
        Check(r.StepCount() == 8, "the steps are counted");

        r.Clear();
        r.Add(edit({ "a" }, { ".on = true" }));
        writes(r, "find(\"a\").on = true;\n", "an object that was there is reached");
        r.Add(edit({ "b" }, { ".on = true" }));
        r.Add(edit({ "a" }, { ".blink(2)" }));
        writes(r, "const lamp1 = find(\"a\");\nlamp1.on = true;\nfind(\"b\").on = true;\nlamp1.blink(2);\n", "and named when it is spoken of twice");
        r.Add(edit({ "far" }, { ".on = true" }, "Switch on"));
        r.Add(edit({ "far", "b" }, { ".on = false" }, "Switch off"));
        Check(r.Script().find("// Not recorded: Switch on\n// Not recorded: Switch off\n") != std::string::npos, "what is out of reach is noted: " + r.Script());

        r.Clear();
        r.Add(edit({ "a" }, { ".x = 1" }));
        r.Add(edit({ "b" }, { ".x = 2" }), "other");
        r.Add(edit({ "a" }, { ".y = 3" }));
        Check(r.TakeBack() && r.TakeBack() && !r.TakeBack(), "undo takes the steps of its own history back");
        writes(r, "find(\"b\").x = 2;\n", "and leaves the others");
        Check(r.BringBack() && r.Script() == "find(\"b\").x = 2;\nfind(\"a\").x = 1;\n", "redo brings one back, at the end");
        r.Add(edit({ "a" }, { ".x = 9" }));
        Check(!r.BringBack(), "after another step there is nothing to redo");

        r.Clear();
        r.Add(edit({ "a" }, { ".move(1)" }));
        r.Add(edit({ "a" }, { ".move(3)" }), "", true);
        writes(r, "find(\"a\").move(3);\n", "a step can stand for the one before as well");
        r.TakeBack();
        writes(r, "find(\"a\").move(1);\n", "which is there again when it is undone");

        r.Clear();
        r.beginning.NameList({ "a", "b" }, "chosen", "list");
        r.beginning.Leave("page", "1");
        Rec::Step on("Page");
        on.Need("page", "1");
        on.Edit({ "a", "b" }, { ".on = true" });
        r.Add(on);
        Rec::Step two("Page");
        two.Need("page", "2");
        two.Say("print(" + Rec::Objects({ "b", "a" }) + ", " + Rec::Object("a") + ")");
        r.Add(two);
        r.Add(two);
        writes(r, "const chosen = list;\nfor (shape in chosen) shape.on = true;\npage = 2;\nprint([chosen[1], chosen[0]], chosen[0]);\nprint([chosen[1], chosen[0]], chosen[0]);\n",
               "a list has one name; a setting is written when it is another");
        const std::string script = r.Script({ "First", "Second" });
        Check(script.rfind("// First\n// Second\n\nconst", 0) == 0, "the lines above it are comments");
    }

    std::printf("%d failure(s)\n", failures);
    return std::min(failures, 100);
}
